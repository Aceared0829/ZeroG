"""Remove the old player SCS component after building ZeroGEditor."""
import unreal as ue

bp = ue.load_asset("/Game/ZeroG/Characters/Player/Blueprints/BP_ZeroGPlayerCharacter")
system = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
lib = ue.SubobjectDataBlueprintFunctionLibrary
handles = system.k2_gather_subobject_data_for_blueprint(bp)
components = {}
for handle in handles:
    obj = lib.get_object(lib.get_data(handle))
    if isinstance(obj, ue.TraversalComponent):
        components[obj.get_name()] = (handle, obj)

ue.log_warning(f"Player traversal components: {list(components)}")
native = components["TraversalComp"][1]
if "Traversal_GEN_VARIABLE" in components:
    old_handle, old = components["Traversal_GEN_VARIABLE"]
    for key in ("StandingReach", "RunningReach", "AirEndHeight", "Mesh", "BannedTags",
                "MinLedgeWidth", "bPersistentShowTrace", "bShowTrace", "bTraceComplex",
                "MinFrontLedgeDepth", "TraversalMontagesChooser"):
        before = old.get_editor_property(key)
        after = native.get_editor_property(key)
        if before != after and str(before) != str(after):
            raise RuntimeError(f"Review {key} before migrating: {before} -> {after}")
    if system.delete_subobject(handles[0], old_handle, bp) != 1:
        raise RuntimeError("Failed to remove old Traversal component")
    ue.BlueprintEditorLibrary.compile_blueprint(bp)
    if not ue.EditorAssetLibrary.save_loaded_asset(bp):
        raise RuntimeError("Failed to save player blueprint")
