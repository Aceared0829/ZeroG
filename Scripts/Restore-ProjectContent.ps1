#requires -Version 7.0
[CmdletBinding()]
param(
    [string]$ProjectRoot = (Split-Path -Parent $PSScriptRoot),
    [string]$ManifestPath,
    [string]$CacheDirectory,
    [switch]$CacheOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Assert-NoReparsePoint([string]$Path) {
    $current = [IO.Path]::GetFullPath($Path)
    while ($current) {
        $item = Get-Item -LiteralPath $current -Force -ErrorAction SilentlyContinue
        if ($null -ne $item) {
            if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Reparse points are not allowed: $current"
            }
        }
        $parent = [IO.Path]::GetDirectoryName($current)
        if ($parent -eq $current) { break }
        $current = $parent
    }
}

function Get-RequiredString($Object, [string]$Name) {
    if ($Object -isnot [Collections.IDictionary] -or !$Object.Contains($Name) -or $Object[$Name] -isnot [string] -or !$Object[$Name]) {
        throw "Manifest requires a nonempty string: $Name"
    }
    return $Object[$Name]
}

function Get-RequiredSize($Object) {
    if ($Object -isnot [Collections.IDictionary] -or !$Object.Contains('size') -or $Object.size -isnot [ValueType] -or "$($Object.size)" -notmatch '^\d+$') {
        throw 'Manifest size must be a nonnegative integer.'
    }
    try { return [long]$Object.size } catch { throw 'Manifest size exceeds Int64.' }
}

function Get-RequiredHash($Object) {
    $value = Get-RequiredString $Object 'sha256'
    if ($value -cnotmatch '^[0-9a-fA-F]{64}$') { throw 'Manifest sha256 must contain exactly 64 hexadecimal characters.' }
    return $value.ToLowerInvariant()
}

function Get-ContentDestination([string]$RelativePath) {
    if (!$RelativePath.StartsWith('Content/', [StringComparison]::Ordinal) -and
        !$RelativePath.StartsWith('Plugins/MotionMatchingInCpp/Content/', [StringComparison]::Ordinal)) {
        throw "Path is outside the permitted Content directories: $RelativePath"
    }
    if ($RelativePath -match '[\\:\x00-\x1f<>"|?*]' -or [IO.Path]::IsPathRooted($RelativePath)) {
        throw "Invalid content path: $RelativePath"
    }
    foreach ($segment in $RelativePath.Split('/')) {
        if (!$segment -or $segment -in @('.', '..') -or $segment -match '[ .]$' -or
            $segment -match '^(?i:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)') {
            throw "Invalid content path segment: $RelativePath"
        }
    }
    $fullPath = [IO.Path]::GetFullPath((Join-Path $ProjectRoot $RelativePath))
    $rootPrefix = $ProjectRoot.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    if (!$fullPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Content path escapes ProjectRoot: $RelativePath"
    }
    return $fullPath
}

function Get-StreamDigest([IO.Stream]$Stream, [long]$ExpectedSize) {
    $hasher = [Security.Cryptography.SHA256]::Create()
    try {
        $buffer = [byte[]]::new(1MB)
        [long]$total = 0
        while (($count = $Stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
            $total += $count
            if ($total -gt $ExpectedSize) { throw 'Stream exceeds its declared size.' }
            [void]$hasher.TransformBlock($buffer, 0, $count, $null, 0)
        }
        [void]$hasher.TransformFinalBlock([byte[]]::new(0), 0, 0)
        if ($total -ne $ExpectedSize) { throw 'Stream size does not match the manifest.' }
        return [BitConverter]::ToString($hasher.Hash).Replace('-', '').ToLowerInvariant()
    }
    finally { $hasher.Dispose() }
}

function Assert-FileDigest([string]$Path, [long]$Size, [string]$Hash) {
    Assert-NoReparsePoint $Path
    $stream = [IO.File]::Open($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        if ($stream.Length -ne $Size -or (Get-StreamDigest $stream $Size) -ne $Hash) {
            throw "File size or SHA256 mismatch: $Path"
        }
    }
    finally { $stream.Dispose() }
}

function Assert-Target([string]$Path, [long]$Size, [string]$Hash) {
    Assert-NoReparsePoint $Path
    $parent = [IO.Path]::GetDirectoryName($Path)
    while ($parent -and $parent.Length -ge $ProjectRoot.Length) {
        if ((Test-Path -LiteralPath $parent) -and !(Test-Path -LiteralPath $parent -PathType Container)) {
            throw "A target parent is not a directory: $parent"
        }
        $parent = [IO.Path]::GetDirectoryName($parent)
    }
    if (Test-Path -LiteralPath $Path) {
        if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Target is not a file: $Path" }
        try { Assert-FileDigest $Path $Size $Hash }
        catch { throw "Existing target differs; refusing to overwrite: $Path" }
        return $true
    }
    return $false
}

$ProjectRoot = [IO.Path]::GetFullPath($ProjectRoot)
if (!(Test-Path -LiteralPath $ProjectRoot -PathType Container)) { throw 'ProjectRoot must be an existing directory.' }
Assert-NoReparsePoint $ProjectRoot
if (!$ManifestPath) { $ManifestPath = Join-Path $ProjectRoot 'ContentPacks/manifest.json' }
if (!$CacheDirectory) { $CacheDirectory = Join-Path $ProjectRoot 'Saved/ContentDownloads' }
$ManifestPath = [IO.Path]::GetFullPath($ManifestPath)
$CacheDirectory = [IO.Path]::GetFullPath($CacheDirectory)
Assert-NoReparsePoint $ManifestPath
Assert-NoReparsePoint $CacheDirectory
$manifest = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json -AsHashtable
if ($manifest -isnot [Collections.IDictionary] -or !$manifest.Contains('schemaVersion') -or $manifest.schemaVersion -ne 1) {
    throw 'Unsupported manifest schemaVersion.'
}
$repository = Get-RequiredString $manifest 'repository'
$releaseTag = Get-RequiredString $manifest 'releaseTag'
$sourceRevision = Get-RequiredString $manifest 'sourceRevision'
if ($repository -cnotmatch '^[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9][A-Za-z0-9_.-]*$') { throw 'Invalid GitHub repository.' }
if ($releaseTag -cnotmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$') { throw 'Invalid release tag.' }
if ($sourceRevision -cnotmatch '^[0-9a-fA-F]{7,64}$') { throw 'Invalid source revision.' }
if (!$manifest.Contains('parts') -or !$manifest.Contains('files') -or !$manifest.parts.Count -or !$manifest.files.Count) {
    throw 'Manifest must contain nonempty parts and files arrays.'
}

$parts = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
$files = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
$pathKinds = [Collections.Generic.Dictionary[string, string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($part in $manifest.parts) {
    $name = Get-RequiredString $part 'name'
    if ($name -cnotmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*\.zip$' -or $parts.ContainsKey($name)) { throw "Invalid or duplicate part name: $name" }
    $parts.Add($name, [pscustomobject]@{ Name=$name; Size=(Get-RequiredSize $part); Hash=(Get-RequiredHash $part); Archive=$null })
}
foreach ($file in $manifest.files) {
    $path = Get-RequiredString $file 'path'
    $destination = Get-ContentDestination $path
    $partName = Get-RequiredString $file 'part'
    if (!$parts.ContainsKey($partName) -or $parts[$partName].Name -cne $partName) { throw "Unknown or case-mismatched part: $partName" }
    if ($files.ContainsKey($path)) { throw "Duplicate or case-conflicting manifest path: $path" }
    $files.Add($path, [pscustomobject]@{ Path=$path; Destination=$destination; Part=$partName; Size=(Get-RequiredSize $file); Hash=(Get-RequiredHash $file); Entry=$null; Skip=$false })
    $segments = $path.Split('/')
    for ($index = 1; $index -le $segments.Length; $index++) {
        $prefix = [string]::Join('/', $segments[0..($index - 1)])
        $kind = if ($index -eq $segments.Length) { 'file' } else { 'directory' }
        $identity = "$kind`n$prefix"
        if ($pathKinds.ContainsKey($prefix) -and $pathKinds[$prefix] -cne $identity) { throw "File/directory or case conflict: $prefix" }
        $pathKinds[$prefix] = $identity
    }
}

# Reject every existing-file conflict before downloading or creating any content file.
foreach ($file in $files.Values) { $file.Skip = Assert-Target $file.Destination $file.Size $file.Hash }
[void][IO.Directory]::CreateDirectory($CacheDirectory)
$openedArchives = [Collections.Generic.List[IDisposable]]::new()
try {
    foreach ($part in $parts.Values) {
        $archivePath = Join-Path $CacheDirectory $part.Name
        Assert-NoReparsePoint $archivePath
        if (!(Test-Path -LiteralPath $archivePath)) {
            if ($CacheOnly) { throw "CacheOnly: missing content part: $($part.Name)" }
            $temporaryDownload = Join-Path $CacheDirectory ('.download-' + [guid]::NewGuid().ToString('N') + '.tmp')
            $uri = 'https://github.com/' + $repository + '/releases/download/' + [Uri]::EscapeDataString($releaseTag) + '/' + [Uri]::EscapeDataString($part.Name)
            try {
                Write-Host "Downloading $($part.Name)..."
                Invoke-WebRequest -Uri $uri -OutFile $temporaryDownload
                Assert-FileDigest $temporaryDownload $part.Size $part.Hash
                Assert-NoReparsePoint $archivePath
                [IO.File]::Move($temporaryDownload, $archivePath, $false)
            }
            finally {
                if (Test-Path -LiteralPath $temporaryDownload -PathType Leaf) { Remove-Item -LiteralPath $temporaryDownload }
            }
        }
        # Keep read-only handles open through extraction so a verified package cannot be replaced on Windows.
        $stream = [IO.File]::Open($archivePath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
        try {
            if ($stream.Length -ne $part.Size -or (Get-StreamDigest $stream $part.Size) -ne $part.Hash) {
                throw "ZIP size or SHA256 mismatch: $($part.Name)"
            }
            $stream.Position = 0
            $archive = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Read, $false)
        }
        catch { $stream.Dispose(); throw }
        $openedArchives.Add($archive)
        $part.Archive = $archive
        foreach ($entry in $archive.Entries) {
            $entryPath = $entry.FullName
            [void](Get-ContentDestination $entryPath)
            if (!$files.ContainsKey($entryPath)) { throw "ZIP entry is not listed in the manifest: $entryPath" }
            $file = $files[$entryPath]
            if ($file.Path -cne $entryPath -or $file.Part -cne $part.Name -or $null -ne $file.Entry) {
                throw "Duplicate, misplaced or case-conflicting ZIP entry: $entryPath"
            }
            $unixType = ($entry.ExternalAttributes -shr 16) -band 0xF000
            if ($unixType -notin @(0, 0x8000) -or ($entry.ExternalAttributes -band 0x400) -ne 0) { throw "Non-regular ZIP entry is not allowed: $entryPath" }
            if ($entry.Length -ne $file.Size) { throw "ZIP entry size mismatch: $entryPath" }
            $entryStream = $entry.Open()
            try {
                if ((Get-StreamDigest $entryStream $file.Size) -ne $file.Hash) { throw "ZIP entry SHA256 mismatch: $entryPath" }
            }
            finally { $entryStream.Dispose() }
            $file.Entry = $entry
        }
    }
    foreach ($file in $files.Values) {
        if ($null -eq $file.Entry) { throw "Manifest file is missing from its ZIP: $($file.Path)" }
    }

    # All packages and entry streams passed validation; now perform another global target preflight.
    foreach ($file in $files.Values) { $file.Skip = Assert-Target $file.Destination $file.Size $file.Hash }
    $restored = 0
    $skipped = 0
    foreach ($file in $files.Values) {
        if ($file.Skip) { $skipped++; continue }
        Assert-NoReparsePoint $file.Destination
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($file.Destination))
        $temporaryFile = $file.Destination + '.' + [guid]::NewGuid().ToString('N') + '.tmp'
        try {
            $inputStream = $file.Entry.Open()
            try {
                $outputStream = [IO.File]::Open($temporaryFile, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
                try { $inputStream.CopyTo($outputStream) }
                finally { $outputStream.Dispose() }
            }
            finally { $inputStream.Dispose() }
            Assert-FileDigest $temporaryFile $file.Size $file.Hash
            Assert-NoReparsePoint $file.Destination
            [IO.File]::Move($temporaryFile, $file.Destination, $false)
            $restored++
        }
        finally {
            if (Test-Path -LiteralPath $temporaryFile -PathType Leaf) { Remove-Item -LiteralPath $temporaryFile }
        }
    }
    Write-Host "Content verified: $($files.Count) files; restored $restored; unchanged $skipped."
}
finally {
    foreach ($archive in $openedArchives) { $archive.Dispose() }
}
