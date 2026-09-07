#requires -Version 7.0
[CmdletBinding()]
param([string]$TestRoot)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$restoreScript = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../Restore-ProjectContent.ps1'))
if (!$TestRoot) { $TestRoot = Join-Path $PSScriptRoot ('../../Saved/RestoreScriptTests/' + [guid]::NewGuid().ToString('N')) }
$TestRoot = [IO.Path]::GetFullPath($TestRoot)
$current = $TestRoot
while ($current) {
    if ((Test-Path -LiteralPath $current) -and ((Get-Item -LiteralPath $current -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "TestRoot cannot contain reparse points: $current"
    }
    $current = [IO.Path]::GetDirectoryName($current)
}
if (Test-Path -LiteralPath $TestRoot) { throw 'TestRoot must not already exist.' }
[void][IO.Directory]::CreateDirectory($TestRoot)

function Assert-True([bool]$Condition, [string]$Message) {
    if (!$Condition) { throw "Assertion failed: $Message" }
}

function Get-TestPath([string]$RelativePath) {
    $path = [IO.Path]::GetFullPath((Join-Path $TestRoot $RelativePath))
    $prefix = $TestRoot.TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    if (!$path.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) { throw 'Test path escapes TestRoot.' }
    return $path
}

function Get-Hash([byte[]]$Bytes) {
    $hasher = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($hasher.ComputeHash($Bytes)).Replace('-', '').ToLowerInvariant() }
    finally { $hasher.Dispose() }
}

function New-TestCase([string]$Name, [object[]]$Entries) {
    $root = Get-TestPath $Name
    $cache = Get-TestPath "$Name/Saved/ContentDownloads"
    $manifestPath = Get-TestPath "$Name/ContentPacks/manifest.json"
    [void][IO.Directory]::CreateDirectory($cache)
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($manifestPath))
    $zipPath = Join-Path $cache 'ZeroG-content-01.zip'
    $stream = [IO.File]::Open($zipPath, [IO.FileMode]::CreateNew)
    $archive = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create, $false)
    $files = @()
    try {
        foreach ($entry in $Entries) {
            $bytes = [Text.Encoding]::UTF8.GetBytes($entry.Text)
            $zipEntry = $archive.CreateEntry($entry.Path)
            $entryStream = $zipEntry.Open()
            try { $entryStream.Write($bytes, 0, $bytes.Length) }
            finally { $entryStream.Dispose() }
            $files += @{ path=$entry.Path; size=$bytes.LongLength; sha256=(Get-Hash $bytes); part='ZeroG-content-01.zip' }
        }
    }
    finally { $archive.Dispose() }
    $manifest = @{
        schemaVersion=1; repository='Aceared0829/ZeroG'; releaseTag='v0.1.0-editable-preview'; sourceRevision=('a' * 40)
        parts=@(@{ name='ZeroG-content-01.zip'; size=([IO.FileInfo]$zipPath).Length; sha256=(Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant() })
        files=$files
    }
    [IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 8))
    return [pscustomobject]@{ Root=$root; Cache=$cache; ManifestPath=$manifestPath; Manifest=$manifest; Zip=$zipPath }
}

function Save-Manifest($Case) {
    [IO.File]::WriteAllText($Case.ManifestPath, ($Case.Manifest | ConvertTo-Json -Depth 8))
}

function Invoke-Restore($Case) {
    & $restoreScript -ProjectRoot $Case.Root -ManifestPath $Case.ManifestPath -CacheOnly
}

function Assert-Rejected($Case, [string]$MessagePattern) {
    $rejected = $false
    try { Invoke-Restore $Case }
    catch {
        $rejected = $true
        Assert-True ($_.Exception.Message -match $MessagePattern) "Unexpected rejection: $($_.Exception.Message)"
    }
    Assert-True $rejected 'Unsafe input was accepted.'
}

$standardEntries = @(
    @{ Path='Content/Tests/A.uasset'; Text='asset A' },
    @{ Path='Plugins/MotionMatchingInCpp/Content/Tests/B.uasset'; Text='asset B' }
)

$valid = New-TestCase 'valid' $standardEntries
Invoke-Restore $valid
foreach ($entry in $standardEntries) {
    $path = Join-Path $valid.Root $entry.Path
    Assert-True ([IO.File]::ReadAllText($path) -ceq $entry.Text) 'Restored bytes differ.'
}
$before = (Get-Item -LiteralPath (Join-Path $valid.Root $standardEntries[0].Path)).LastWriteTimeUtc
Invoke-Restore $valid
Assert-True ((Get-Item -LiteralPath (Join-Path $valid.Root $standardEntries[0].Path)).LastWriteTimeUtc -eq $before) 'Idempotent restore rewrote a file.'
Write-Host 'PASS: valid content and idempotent restore'

$tampered = New-TestCase 'tampered-zip' $standardEntries
$stream = [IO.File]::Open($tampered.Zip, [IO.FileMode]::Open, [IO.FileAccess]::Write)
try { $stream.WriteByte(0) } finally { $stream.Dispose() }
Assert-Rejected $tampered 'SHA256 mismatch'
Assert-True (!(Test-Path -LiteralPath (Join-Path $tampered.Root 'Content'))) 'Tampered ZIP wrote content.'
Write-Host 'PASS: tampered ZIP rejected before extraction'

$traversal = New-TestCase 'manifest-traversal' @(@{ Path='Content/../escaped.uasset'; Text='escape' })
Assert-Rejected $traversal 'Invalid content path segment'
Assert-True (!(Test-Path -LiteralPath (Join-Path $traversal.Root 'escaped.uasset'))) 'Traversal escaped Content.'
$zipTraversal = New-TestCase 'zip-traversal' @(@{ Path='../escaped.uasset'; Text='escape' })
$zipTraversal.Manifest.files[0].path = 'Content/Tests/A.uasset'
Save-Manifest $zipTraversal
Assert-Rejected $zipTraversal 'outside the permitted Content'
Assert-True (!(Test-Path -LiteralPath (Get-TestPath 'escaped.uasset'))) 'ZIP traversal escaped the case root.'
Write-Host 'PASS: manifest and ZIP traversal rejected'

$conflict = New-TestCase 'existing-conflict' $standardEntries
$conflictPath = Join-Path $conflict.Root $standardEntries[1].Path
[void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($conflictPath))
[IO.File]::WriteAllText($conflictPath, 'user-owned changes')
Assert-Rejected $conflict 'refusing to overwrite'
Assert-True ([IO.File]::ReadAllText($conflictPath) -ceq 'user-owned changes') 'Existing content was overwritten.'
Assert-True (!(Test-Path -LiteralPath (Join-Path $conflict.Root $standardEntries[0].Path))) 'Preflight failure partially extracted files.'
Write-Host 'PASS: existing conflict preserves every target'

$badEntry = New-TestCase 'entry-digest' $standardEntries
$badEntry.Manifest.files[1].sha256 = '0' * 64
Save-Manifest $badEntry
Assert-Rejected $badEntry 'ZIP entry SHA256 mismatch'
Assert-True (!(Test-Path -LiteralPath (Join-Path $badEntry.Root 'Content'))) 'Bad entry hash partially extracted content.'
Write-Host 'PASS: entry digest checked before any extraction'

$duplicate = New-TestCase 'duplicate-entry' @(@{ Path='Content/A.uasset'; Text='same' }, @{ Path='Content/A.uasset'; Text='same' })
$duplicate.Manifest.files = @($duplicate.Manifest.files[0])
Save-Manifest $duplicate
Assert-Rejected $duplicate 'Duplicate, misplaced or case-conflicting ZIP entry'
$caseConflict = New-TestCase 'case-conflict' @(@{ Path='Content/A.uasset'; Text='A' }, @{ Path='Content/a.uasset'; Text='a' })
Assert-Rejected $caseConflict 'Duplicate or case-conflicting manifest path'
$directoryCaseConflict = New-TestCase 'directory-case-conflict' @(@{ Path='Content/Folder/A.uasset'; Text='A' }, @{ Path='Content/folder/B.uasset'; Text='B' })
Assert-Rejected $directoryCaseConflict 'File/directory or case conflict'
Write-Host 'PASS: duplicate entries and case conflicts rejected'

$absolute = New-TestCase 'absolute-path' $standardEntries
$absolute.Manifest.files[0].path = [IO.Path]::Combine($absolute.Root, 'escaped.uasset')
Save-Manifest $absolute
Assert-Rejected $absolute 'outside the permitted Content'
Write-Host 'PASS: absolute manifest path rejected'

$linked = New-TestCase 'linked-directory' $standardEntries
$linkTarget = Get-TestPath 'linked-directory/RedirectedContent'
[void][IO.Directory]::CreateDirectory($linkTarget)
$linkPath = Get-TestPath 'linked-directory/Content'
$linkType = if ($IsWindows) { 'Junction' } else { 'SymbolicLink' }
New-Item -ItemType $linkType -Path $linkPath -Target $linkTarget | Out-Null
Assert-Rejected $linked 'Reparse points are not allowed'
Assert-True (@(Get-ChildItem -LiteralPath $linkTarget -Force).Count -eq 0) 'Reparse target received content.'
Write-Host 'PASS: reparse directory rejected without writing through it'

Write-Host "All restore regression tests passed. Fixtures retained at: $TestRoot"
