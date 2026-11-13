"""Exercise the actual transplanted runtime without needing a graphics window."""
import ctypes as c
from pathlib import Path
import json
import math
import struct

root = Path(__file__).resolve().parent.parent
class Surface(c.Structure):
    _fields_ = [('vertices', (c.c_int16*3)*3), ('type', c.c_int16), ('terrain', c.c_uint16)]
class Input(c.Structure):
    _fields_ = [('stickX', c.c_int16), ('stickY', c.c_int16), ('buttons', c.c_uint16),
                ('waterHeight', c.c_float), ('viewYaw', c.c_int16), ('useHostCamera', c.c_uint8)]
class State(c.Structure):
    _fields_ = [('position', c.c_float*3), ('velocity', c.c_float*3), ('cameraPosition', c.c_float*3),
                ('cameraFocus', c.c_float*3), ('cameraFov', c.c_float), ('faceAngle', c.c_int16*3),
                ('animation', c.c_int16), ('animationFrame', c.c_int16), ('action', c.c_uint32),
                ('flags', c.c_uint32), ('particles', c.c_uint32), ('health', c.c_int16),
                ('grounded', c.c_uint8), ('attack', c.c_uint8), ('forwardVelocity', c.c_float)]
class Joint(c.Structure):
    _fields_ = [('translation', c.c_int16*3), ('parent', c.c_int16)]
Matrix = (c.c_float*4)*4
dll = c.CDLL(str(root / '.build/sm64/SK64Mario.dll'))
dll.sk64_load_animations.argtypes = [c.c_char_p]
dll.sk64_set_surfaces.argtypes = [c.POINTER(Surface), c.c_uint32]
dll.sk64_reset.argtypes = [c.c_float, c.c_float, c.c_float, c.c_int16]
dll.sk64_tick.argtypes = [c.POINTER(Input), c.POINTER(State)]
dll.sk64_sample_pose.argtypes = [c.POINTER(Joint), c.c_uint32, c.POINTER(Matrix)]
dll.sk64_sample_host_pose.argtypes = [c.POINTER(Joint), c.c_uint32, c.POINTER(Matrix),
                                    c.c_int, c.POINTER(c.c_float), c.c_int16, c.c_float]
dll.sk64_next_sound.restype = c.c_uint32
dll.sk64_attack_at.argtypes = [c.POINTER(c.c_float)]
FloorProbe = c.CFUNCTYPE(c.c_int, c.c_float, c.c_float, c.c_float, c.c_float,
                        c.POINTER(c.c_float), c.POINTER(c.c_float))
dll.sk64_set_floor_probe.argtypes = [FloorProbe]
dll.sk64_set_floor_probe.restype = None
WallSweep = c.CFUNCTYPE(c.c_int, c.POINTER(c.c_float), c.POINTER(c.c_float),
                        c.c_float, c.POINTER(c.c_float))
dll.sk64_set_wall_sweep.argtypes = [WallSweep]
dll.sk64_set_wall_sweep.restype = None
assert dll.sk64_abi_version() == 3
assert dll.sk64_load_animations(str(root/'playable/mario-animations.bin').encode()) == 209
floor = (Surface*2)()
for s, vs in zip(floor, [[(-8000,0,-8000),(-8000,0,8000),(8000,0,8000)], [(-8000,0,-8000),(8000,0,8000),(8000,0,-8000)]]):
    for v, xyz in zip(s.vertices, vs): v[:] = xyz
assert dll.sk64_set_surfaces(floor, 2) == 2
def tick(x=0,y=0,buttons=0,water=-11000,view_yaw=None):
    state = State()
    inputs = Input(x, y, buttons, water, view_yaw or 0, view_yaw is not None)
    assert dll.sk64_tick(c.byref(inputs), c.byref(state))
    assert all(math.isfinite(v) for v in [*state.position, *state.cameraPosition, *state.cameraFocus])
    assert 0 <= state.animation < 209, state.animation
    return state
def reset():
    assert dll.sk64_reset(0,0,0,0)
    for _ in range(3): tick()
report = {}
reset()
state = tick()
assert state.grounded and abs(state.position[1]) < .01
report['idle'] = hex(state.action)

# A raised Lighthouse prop competes with the imported ground beneath it.
@FloorProbe
def raised_floor(x, z, top, bottom, height, normal):
    if abs(x) < 50 and abs(z) < 50 and bottom < 24 < top:
        height[0] = 24
        normal[0], normal[1], normal[2] = 0, 1, 0
        return 1
    return 0

dll.sk64_set_floor_probe(raised_floor)
reset()
state = tick()
assert state.grounded and abs(state.position[1] - 24) < .01
heights = [tick(buttons=0x8000).position[1] for _ in range(40)]
assert max(heights) > 124 and abs(heights[-1] - 24) < .01
for _ in range(40): state = tick(0, 80)
assert state.grounded and abs(state.position[1]) < .01
dll.sk64_set_floor_probe(FloorProbe())
report['raised_host_floor'] = True
reset()

door_closed = True

@WallSweep
def door_wall(start, end, radius, normal):
    limit = 160 - radius
    if door_closed and 0 < end[1] < 180 and start[2] <= limit < end[2]:
        end[2] = limit
        normal[0], normal[1], normal[2] = 0, 0, -1
        return 1
    return 0

dll.sk64_set_wall_sweep(door_wall)
for _ in range(40): state = tick(y=-80, view_yaw=0)
assert 80 < state.position[2] < 160, state.position[2]
door_closed = False
for _ in range(20): state = tick(y=-80, view_yaw=0)
assert state.position[2] > 200, state.position[2]
dll.sk64_set_wall_sweep(WallSweep())
report['host_door_closed_and_open'] = True
reset()

for _ in range(60): state = tick(0,80)
assert state.forwardVelocity > 25, state.forwardVelocity
report['run_speed'] = state.forwardVelocity
reset()
heights = [tick(buttons=0x8000).position[1] for _ in range(40)]
assert max(heights) > 100 and abs(heights[-1]) < .01, heights
report['jump_peak'] = max(heights)
jump_cues = []
while sound := dll.sk64_next_sound():
    jump_cues.append((sound >> 28, (sound >> 16) & 0xff))
assert any(bank == 2 for bank, _ in jump_cues), jump_cues
assert any(bank == 0 and event < 8 for bank, event in jump_cues), jump_cues
assert any(bank == 0 and 8 <= event < 16 for bank, event in jump_cues), jump_cues
report['jump_sound_cues'] = jump_cues
reset()
short = [tick(buttons=0x8000).position[1]] + [tick().position[1] for _ in range(39)]
assert max(short) < max(heights), (max(short), max(heights))
report['tap_jump_peak'] = max(short)
reset()
for _ in range(30): tick(0,80)
tick(0,80,0x2000)
state = tick(0,80,0xA000)
report['long_jump_action'] = hex(state.action)
assert state.action == 0x03000888, hex(state.action)
report['long_jump_speed'] = state.forwardVelocity
assert state.forwardVelocity >= 30
reset()
for _ in range(8): tick(buttons=0x8000)
state = tick(buttons=0x2000)
assert state.action == 0x008008A9, hex(state.action)
report['ground_pound_action'] = hex(state.action)
for _ in range(25):
    state = tick()
    if state.velocity[1] < 0:
        break
target = (c.c_float*3)(*state.position)
target[1] -= 25.0
assert dll.sk64_attack_at(target) == 3  # SK64_ATTACK_GROUND_POUND
report['ground_pound_hitbox'] = True
for _ in range(40):
    state = tick()
    if state.grounded:
        break
assert state.action == 0x0080023C
for _ in range(3):
    assert dll.sk64_attack_at(state.position) == 3
    state = tick()
report['ground_pound_landing_hitbox'] = True

def attack_in_front(state):
    angle = state.faceAngle[1] * math.tau / 65536
    target = (c.c_float*3)(state.position[0] + 35 * math.sin(angle),
                           state.position[1],
                           state.position[2] + 35 * math.cos(angle))
    return dll.sk64_attack_at(target)

reset()
tick(buttons=0x4000)
assert 1 in [attack_in_front(tick()) for _ in range(12)]  # Punch
reset()
tick(buttons=0x8000)
tick(buttons=0x4000)
assert 2 in [attack_in_front(tick()) for _ in range(12)]  # Jump kick
reset()
for _ in range(45):
    tick(y=80)
for _ in range(5):
    tick(y=80, buttons=0x8000)
tick(y=80, buttons=0x4000)
assert 4 in [attack_in_front(tick(y=80)) for _ in range(12)]  # Dive
report['punch_kick_and_dive_hitboxes'] = True

model = (root/'playable/mario-model.bin').read_bytes()
magic, joint_count, _ = struct.unpack_from('<8sII', model)
assert magic == b'SK64MD01' and joint_count == 20
joints = (Joint*joint_count).from_buffer_copy(model, 16)
pose = (Matrix*joint_count)()
origin = (c.c_float*3)(0, 0, 0)
for host_action in (0, 1):  # Idle and walk, used during room transitions.
    assert dll.sk64_sample_host_pose(joints, joint_count, pose, host_action, origin, 0, 0)
    assert pose[0][3][1] > 35, pose[0][3][1]
report['host_pose_root_height'] = True
reset()
assert dll.sk64_sample_pose(joints, joint_count, pose)
idle_pose = bytes(pose)
for _ in range(5): tick(buttons=0x8000)
assert dll.sk64_sample_pose(joints, joint_count, pose)
assert bytes(pose) != idle_pose
assert all(math.isfinite(value) for matrix in pose for row in matrix for value in row)
report['animated_joints'] = joint_count
hurt = 2  # SK64_HOST_HURT
assert dll.sk64_sample_host_pose(joints, joint_count, pose, hurt, (c.c_float*3)(0, 0, 0), 0, 0)
hurt_pose = bytes(pose)
assert dll.sk64_sample_host_pose(joints, joint_count, pose, hurt, (c.c_float*3)(0, 0, 0), 0, 8)
assert bytes(pose) != hurt_pose
report['animated_hurt_pose'] = True

reset()
before = tick()
tick(buttons=0x0002)
for _ in range(15): after = tick()
assert math.dist(before.cameraPosition, after.cameraPosition) > 100
report['camera_c_left_displacement'] = math.dist(before.cameraPosition, after.cameraPosition)

reset()
for _ in range(60):
    state = tick(y=80, view_yaw=0x4000)
assert state.position[0] < -600 and abs(state.velocity[2]) < 1
report['host_camera_relative_movement'] = True

overlapping = (Surface*3)()
overlapping[0], overlapping[1] = floor
for vertex, xyz in zip(overlapping[2].vertices, [(-800, 200, -800), (-800, -400, 800), (800, -400, 0)]):
    vertex[:] = xyz
assert dll.sk64_set_surfaces(overlapping, 3) == 3
reset()
assert abs(tick().position[1]) < .01
report['overlapping_floor'] = True

doorway = (Surface*4)()
doorway[0], doorway[1] = floor
for surface, vertices in zip(doorway[2:], [[(-300,152,100),(300,152,600),(-300,152,600)],
                                           [(-300,152,100),(300,152,100),(300,152,600)]]):
    for vertex, xyz in zip(surface.vertices, vertices):
        vertex[:] = xyz
assert dll.sk64_set_surfaces(doorway, 4) == 4
reset()
for _ in range(40):
    state = tick(y=80, view_yaw=-0x8000)
assert state.position[2] > 650
report['doorway_clearance'] = True

for surface in floor:
    for vertex in surface.vertices:
        vertex[0] += 19000
        vertex[2] += 19000
assert dll.sk64_set_surfaces(floor, 2) == 2
assert not dll.sk64_reset(0,0,0,0)
assert dll.sk64_reset(19000,0,19000,0)
assert tick().grounded
report['extended_map_floor'] = [19000, 0, 19000]
print(json.dumps(report, indent=2))
(root/'logs/sm64-smoke-results.json').write_text(json.dumps(report, indent=2))
