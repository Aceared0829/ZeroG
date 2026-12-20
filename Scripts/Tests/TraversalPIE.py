"""Check the restored player in a fresh MainMap PIE instance without saving assets."""
import time
import traceback

import unreal as ue


class TraversalPIE:
    def __init__(self):
        self.editor = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
        self.worlds = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
        self.deadline = time.monotonic() + 45
        self.pressed = None
        self.released = False
        self.respawned = False
        self.jumped = False

    def start(self):
        assert not self.editor.is_in_play_in_editor()
        assert self.worlds.get_editor_world().get_name() == 'MainMap'
        ue.EditorPythonScripting.set_keep_python_script_alive(True)
        self.editor.editor_request_begin_play()
        self.handle = ue.register_slate_post_tick_callback(self.tick)

    def tick(self, delta):
        try:
            if time.monotonic() > self.deadline:
                raise TimeoutError('No player or jump response on MainMap')
            if not self.advance():
                return
            ue.log('TraversalPIE PASS')
        except Exception:
            ue.log_error('TraversalPIE FAIL ' + traceback.format_exc())
        ue.unregister_slate_post_tick_callback(self.handle)
        if self.editor.is_in_play_in_editor():
            self.editor.editor_request_end_play()
        ue.EditorPythonScripting.set_keep_python_script_alive(False)

    def advance(self):
        world = self.worlds.get_game_world()
        if not world:
            return False
        player = ue.GameplayStatics.get_player_pawn(world, 0)
        if not player:
            pc = ue.GameplayStatics.get_player_controller(world, 0)
            if pc and not self.respawned:
                self.respawned = True
                ue.GameplayStatics.get_game_mode(world).restart_player_at_transform(
                    pc, ue.Transform(location=[0, 0, 700]))
            return False
        now = ue.GameplayStatics.get_time_seconds(world)
        if self.pressed is None:
            if now < 2 or abs(player.get_velocity().z) > 1:
                return False
            assert player.get_class().get_name() == 'BP_ZeroGPlayerCharacter_C'
            classes = [c.get_class().get_name() for c in player.get_components_by_class(ue.ActorComponent)]
            assert not {'AC_TraversalLogic_C', 'AC_MyTraversal_Calculations_C'}.intersection(classes), classes
            components = player.get_components_by_class(ue.TraversalComponent)
            assert len(components) == 1 and components[0].get_editor_property('bReplicates')
            chooser = components[0].get_editor_property('TraversalMontagesChooser')
            assert chooser.get_name() == 'CHT_TraversalMontages'
            ue.SystemLibrary.execute_console_command(world, 'Input.+action IA_Jump')
            self.pressed = now
            return False
        self.jumped |= player.get_velocity().z > 150
        if not self.released and now - self.pressed > .15:
            ue.SystemLibrary.execute_console_command(world, 'Input.-action IA_Jump')
            self.released = True
        return self.jumped and self.released and now - self.pressed > 1.2 and abs(player.get_velocity().z) < 1


TraversalPIE().start()
