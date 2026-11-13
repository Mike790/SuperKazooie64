"""Create an isolated build view of the user's Ghostship source, preserving gameplay bodies."""
from pathlib import Path
import re
import hashlib
import json

root = Path(__file__).resolve().parent.parent
source = root / 'Ghostship-develop'
target = root / '.build/sm64-source'
selected = ['mario', 'mario_step', 'camera', 'mario_actions_stationary',
            'mario_actions_moving', 'mario_actions_airborne', 'mario_actions_submerged',
            'mario_actions_automatic', 'mario_actions_object', 'mario_actions_cutscene',
            'mario_misc', 'platform_displacement']
files = list((source / 'include').rglob('*'))
files += list((source / 'src').rglob('*.h'))
files += [source / f'src/game/{name}.c' for name in selected]
files += [source / f'src/engine/{name}.c' for name in ('math_util', 'surface_collision', 'graph_node')]
files += list((source / 'levels').glob('*.h'))
files += list((source / 'src/game/behaviors').glob('*.inc.c'))
files += list((source / 'actors').rglob('*.h'))
files += [source / 'src/game/interaction.c']
manifest = {}
for path in files:
    if not path.is_file():
        continue
    relative = path.relative_to(source)
    data = path.read_text(encoding='utf-8-sig')
    if relative.as_posix() == 'include/macros.h':
        data = data.replace('API_EXTERN __declspec(dllexport)', 'API_EXTERN').replace('API_EXTERN __declspec(dllimport)', 'API_EXTERN')
    if relative.as_posix() == 'src/engine/surface_collision.h':
        # Banjo maps can exceed the original SM64 +/-8192 world boundary.
        # Keep the imported queries and cell size, and extend the grid to s16 coordinates.
        data = re.sub(r'^#define LEVEL_BOUNDARY_MAX .*$', '#define LEVEL_BOUNDARY_MAX SK64_WORLD_LIMIT',
                      data, count=1, flags=re.M)
        data = '#include "sk64.h"\n' + data
    if relative.as_posix() == 'src/engine/surface_collision.c':
        wall_query = data.index('s32 find_wall_collisions(struct WallCollisionData *colData)')
        data = data[:wall_query] + ('int sk64_check_host_wall(struct WallCollisionData *collision);\n\n'
                                    + data[wall_query:])
        start = data.index('    // Increment the debug tracker.', wall_query)
        data = data[:start] + '''    if (!gCheckingSurfaceCollisionsForCamera) {
        numCollisions += sk64_check_host_wall(colData);
    }

''' + data[start:]
        # Banjo's bridge deck overlaps a steeper floor whose first vertex
        # sorts ahead of the deck. Compare actual heights at the query point.
        floor_query = data.index('struct Surface *find_floor_from_list(')
        start = data.index('        *pheight = height;', floor_query)
        end = data.index('    return floor;', start)
        data = data[:start] + '''        if (floor != NULL && height <= *pheight) {
            continue;
        }
        *pheight = height;
        if (interpolate) {
            static struct Surface s;
            s.type = surf->type;
            s.normal.x = nx;
            s.normal.y = ny;
            s.normal.z = nz;
            s.originOffset = oo;
            floor = &s;
        } else {
            floor = surf;
        }
    }
''' + data[end:]
        data = data.replace('find the first floor under a given point', 'find the highest floor under a given point')
        floor_query = data.index('f32 find_floor(f32 xPos,')
        data = data[:floor_query] + '''void sk64_check_host_floor(f32 x, f32 y, f32 z, f32 *height, struct Surface **floor);

''' + data[floor_query:]
        start = data.index('    *pfloor = floor;', floor_query)
        data = data[:start] + '''    if (!gCheckingSurfaceCollisionsForCamera) {
        sk64_check_host_floor(xPos, yPos, zPos, &height, &floor);
    }
''' + data[start:]
    if relative.as_posix() == 'src/game/mario.c':
        data = '#include "sk64.h"\n' + data
        data = re.sub(r'(f32_find_wall_collision\(&m->pos\[0\], &m->pos\[1\], &m->pos\[2\], )(\d+\.0f), (\d+\.0f)\)',
                      r'\g<1>\2 * SK64_MARIO_SCALE, \3 * SK64_MARIO_SCALE)', data)
    if relative.as_posix() == 'src/game/mario_step.c':
        # Scale only body clearance for Banjo's doorways, leaving move physics intact.
        data = '#include "sk64.h"\n' + data
        data = re.sub(r'(resolve_and_return_wall_collisions\(nextPos, )(\d+\.0f), (\d+\.0f)\)',
                      r'\g<1>\2 * SK64_MARIO_SCALE, \3 * SK64_MARIO_SCALE)', data)
        data = re.sub(r'160\.0f(?= [><]=? ceilHeight)|(?<=ceilHeight - floorHeight > )160\.0f',
                      '160.0f * SK64_MARIO_SCALE', data)
    # These are host plugin events, not Mario action logic. Keep vanilla branches active.
    if relative.as_posix() == 'src/game/game_values.h':
        data = data.replace('s32 game_value(s32 id, s32 vanilla);', 's32 game_value(s32 id, s32 vanilla);')
    out = target / relative
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(data, encoding='utf-8')
    manifest[relative.as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
(target / 'source-sha256.json').write_text(json.dumps(manifest, indent=2))
# Copy this input-conditioning routine verbatim, without the rest of SM64's game loop.
init = (source / 'src/game/game_init.c').read_text()
start = init.index('void adjust_analog_stick(')
end = init.index('\n}\n', start) + 3
(target / 'src/game/sk64_input.c').write_text('#include "sm64.h"\n' + init[start:end])
helpers = (source / 'src/game/object_helpers.c').read_text()
pieces = []
for name in ['absf', 'abs_angle_diff', 'linear_mtxf_mul_vec3f', 'linear_mtxf_transpose_mul_vec3f']:
    match = re.search(r'^\w+ ' + name + r'\(', helpers, re.M)
    if match:
        end = helpers.index('\n}\n', match.start()) + 3
        pieces.append(helpers[match.start():end])
(target / 'src/game/sk64_helpers.c').write_text('#include "sm64.h"\n' + '\n'.join(pieces))
interaction = (source / 'src/game/interaction.c').read_text()
start = interaction.index('#define INT_GROUND_POUND_OR_TWIRL')
end = interaction.index('\n\n', start)
(target / 'src/game/sk64_interaction_flags.h').write_text(interaction[start:end] + '\n')
print(f'Prepared {len(manifest)} source/header files from {source}')
