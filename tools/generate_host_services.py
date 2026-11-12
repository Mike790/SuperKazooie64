"""Generate typed host-service placeholders from declarations, never gameplay functions.

This is a build-time inventory for SM64-only presentation/save/level services.
The generated file is reviewable; the action/movement/collision functions are excluded.
"""
from pathlib import Path
import re
root = Path(__file__).resolve().parent.parent
gs = root / '.build/sm64-source'
log = (root / 'logs/sm64-build.log').read_text()
names = sorted(set(re.findall(r'unresolved external symbol (\S+)', log)))
manual = {'alloc_display_list', 'alloc_only_pool_alloc', 'segmented_to_virtual', 'virtual_to_segmented',
          'random_float', 'spawn_object', 'spawn_object_abs_with_rot', 'spawn_object_relative_with_scale',
          'obj_scale', 'obj_set_held_state', 'guMtxF2L', 'gSPDisplayList', 'get_dialog_id', 'play_sound'}
includes = {'sm64.h', 'game/area.h', 'game/level_update.h', 'game/object_list_processor.h',
            'game/rendering_graph_node.h', 'game/paintings.h', 'game/memory.h', 'game/game_init.h',
            'game/main.h', 'audio/external.h'}
headers = []
for path in gs.rglob('*.h'):
    if 'port' in path.parts or 'PR' in path.parts:
        continue
    text = re.sub(r'/\*.*?\*/|//[^\n]*', '', path.read_text(encoding='utf-8'), flags=re.S)
    headers.append((path, text))
definitions, missing = [], []
for name in names:
    if name in manual:
        continue
    if name.startswith('FrameInterpolation_'):
        definitions.append(f'void {name}() {{}}')
        continue
    matches = []
    for path, text in headers:
        for m in re.finditer(r'(?m)^[ \t]*(?:(?:extern_s|extern)\s+)?([\w \t*]+\b' + re.escape(name) + r'\b[^;{}]*);', text):
            matches.append((path, m.group(1).strip()))
    if not matches:
        missing.append(name)
        continue
    path, declaration = matches[0]
    relative = path.relative_to(gs).as_posix()
    includes.add(relative.removeprefix('src/').removeprefix('include/'))
    declaration = re.sub(r'\s+', ' ', declaration)
    is_function = re.search(r'\b' + re.escape(name) + r'\s*\(', declaration)
    if is_function:
        if name.startswith(('mario_', 'perform_', 'find_', 'vec', 'mtxf_')):
            raise RuntimeError('Refusing to stub gameplay function: ' + name)
        prefix = declaration[:is_function.start()].strip()
        # Pointers and arithmetic return types can use zero; struct return types are not expected.
        body = '' if prefix == 'void' else 'return 0;'
        definitions.append(declaration + ' { ' + body + ' }')
    else:
        declaration = declaration.replace('[]', '[1]')
        definitions.append(declaration + ' = {0};')
out = root / 'sm64/host_services.c'
out.write_text('/* Generated SM64-only services. Banjo owns world/audio/saves. */\n' +
               '\n'.join(f'#include "{h}"' for h in sorted(includes)) + '\n\n' + '\n'.join(definitions) + '\n')
print('Generated', len(definitions), 'services; manual unresolved:', ', '.join(missing))
