"""Run with UnrealEditor-Cmd ZeroG.uproject -NullRHI -unattended -ExecutePythonScript=<absolute path>.

Check the player component used by the animation blueprint on a cold PIE start.
Avoid loading the expected animations in this test, since that would hide a missing preload.
"""
import time
import traceback

import unreal as ue


class WeaponPoseTest:
    def __init__(self):
        self.editor = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
        self.worlds = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
        self.deadline = time.monotonic() + 75
        self.started = False
        self.respawned = False
        self.step = 0
        self.start_time = 0
        self.idle = False
        self.moving = False
        self.steps = ('move_walk_front', None, 'GreatSword_Idle', None, 'move_walk_front')

    def start(self):
        assert not self.editor.is_in_play_in_editor()
        assert self.worlds.get_editor_world().get_name() == 'MainMap'
        self.editor.editor_request_begin_play()
        ue.EditorPythonScripting.set_keep_python_script_alive(True)
        self.handle = ue.register_slate_post_tick_callback(self.tick)

    def tick(self, delta_seconds):
        try:
            if time.monotonic() > self.deadline:
                raise TimeoutError(f'Weapon pose test timed out at step {self.step}')
            if not self.advance():
                return
            ue.log('WeaponPosePIE PASS')
        except Exception:
            ue.log_error('WeaponPosePIE FAIL ' + traceback.format_exc())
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
            # Without a viewport camera the origin can collide with the landscape.
            controller = ue.GameplayStatics.get_player_controller(world, 0)
            if controller and not self.respawned:
                self.respawned = True
                ue.GameplayStatics.get_game_mode(world).restart_player_at_transform(
                    controller, ue.Transform(location=[0, 0, 700]))
            return False
        comp = player.get_component_by_class(ue.WeaponComponent)
        now = ue.GameplayStatics.get_time_seconds(world)
        if not self.started:
            if not (comp.first_weapon and comp.second_weapon) or now < 2:
                return False
            for mesh in player.get_components_by_class(ue.SkeletalMeshComponent):
                mesh.set_editor_property('visibility_based_anim_tick_option',
                                         ue.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
            self.started = True
            self.start_time = now
            comp.equip_weapon_to_hand(True)
            return False

        elapsed = now - self.start_time
        expected = self.steps[self.step]
        if expected and elapsed > 1.6:
            player.add_movement_input(ue.Vector(1, 0, 0), 1.0, True)
        if elapsed < 1.2:
            return False
        velocity = player.get_velocity()
        speed = (velocity.x ** 2 + velocity.y ** 2) ** 0.5
        if expected:
            self.idle |= speed < 5
            self.moving |= speed > 100

        def check_pose():
            pose = comp.get_weapon_idle_anim_by_current_weapon()
            name = pose.get_name() if pose else None
            assert name == expected, (self.step, name, expected, speed)

        check_pose()
        if elapsed < 2.7:
            return False
        ue.collect_garbage()
        check_pose()
        ue.log(f'WeaponPosePIE step={self.step} pose={expected} speed={speed:.1f} after GC')
        if expected:
            assert self.idle and self.moving, (self.step, self.idle, self.moving)
        self.step += 1
        if self.step == len(self.steps):
            return True
        self.idle = self.moving = False
        self.start_time = now
        if expected:
            comp.unequip_current_weapon()
        else:
            comp.equip_weapon_to_hand(self.step == 4)
        return False


WeaponPoseTest().start()
