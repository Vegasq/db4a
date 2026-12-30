"""Exercise mouse orders through the native mission loop with real units."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

GAME = Path('build/db4a-port').resolve()
RECORDING = Path('data/recordings/level1atredis.txt').resolve()
GROUP = (33, 34, 36)
SELECTED, ACTIVE = 0xc25c, 0xc578
ACTION, ATTACK, MOVE = 0x54, 0x5a, 0x5c


def unit(index):
    return 0x1000 + 140 * index


def word(ram, addr):
    return struct.unpack_from('>H', ram, addr)[0]


def pointer(ram, addr):
    return struct.unpack_from('>I', ram, addr)[0]


def run(root, frames, **opts):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_CONF='empty.conf', DB4A_SKIPINTRO='0', DB4A_RAMDUMP='1')
    env.update({'DB4A_' + k: str(v) for k, v in opts.items()})
    game = subprocess.run([GAME, str(frames)], cwd=root, env=env, text=True,
                          check=True, capture_output=True, timeout=90)
    assert 'invariants        : all clean' in game.stdout
    if 'LOAD' in opts:
        assert 'resumed from ' + str(opts['LOAD']) in game.stdout, game.stdout[:1000]


def play(root, events, shots, state='mission.state', start=14501, **opts):
    (root / 'buttons').write_text(events)
    run(root, max(shots) - start + 2, LOAD=state, REPLAY='buttons', PPM='result',
        SHOTS=','.join(map(str, shots)), **opts)
    return [(root / f'result.{f}.ram').read_bytes() for f in shots]


def check(root):
    run(root, 14502, REPLAY=RECORDING, WIDE=400, TALL=224, SAVE_AT='14500:mission.state')
    # Drag up and left. Include three friendlies, excluding the harvester.
    box = '14502 mouse 0 153\n14508 box 770 1200 685 1088\n'
    move = '14528 order 816 1040 816 1040\n'
    view = dict(WIDE=640, TALL=360)
    chosen, ordered, arrived = play(root, box + move, [14520, 14550, 15300],
                                     SAVE_AT='14522:group.state', **view)
    assert pointer(chosen, SELECTED) == 0xff0000 + unit(33)
    assert not pointer(chosen, ACTIVE)
    assert pointer(ordered, SELECTED) == pointer(chosen, SELECTED)
    targets = {word(ordered, unit(i) + MOVE) for i in GROUP}
    assert len(targets) == 3 and 0xe0b3 in targets
    assert all(ordered[unit(i) + ACTION] == 1 for i in GROUP)
    assert not word(ordered, unit(37) + MOVE)
    for i in GROUP:
        u = unit(i)
        assert not word(arrived, u + MOVE)
        assert abs(word(arrived, u + 12) // 8 - 816) <= 32
        assert abs(word(arrived, u + 10) // 8 - 1040) <= 32

    # Restore the group in a new process. A left click on the empty tile
    # adjacent to the first unit must neither snap to it nor cancel its trip.
    again, clear = play(root, box + move + '14555 pick 688 1104 688 1104\n',
                        [14550, 14574], 'group.state', 14523, **view)
    assert {word(again, unit(i) + MOVE) for i in GROUP} == targets
    assert not pointer(clear, SELECTED) and not pointer(clear, ACTIVE)
    assert {word(clear, unit(i) + MOVE) for i in GROUP} == targets

    # A single left click replaces a group. An unselected right click
    # cannot start a move, and a building click still selects the yard.
    single, empty, yard = play(root, box + '14526 pick 720 1136 720 1136\n'
                              '14545 pick 688 1104 688 1104\n14555 order 816 1040 816 1040\n'
                              '14578 pick 800 1135 800 1135\n', [14540, 14570, 14600],
                              WIDE=1024, TALL=1024)
    assert pointer(single, SELECTED) == 0xff0000 + unit(34)
    assert not pointer(empty, SELECTED) and not pointer(empty, ACTIVE)
    assert all(not word(empty, unit(i) + MOVE) for i in GROUP)
    assert pointer(yard, ACTIVE) == 0xff4eb8 and not pointer(yard, SELECTED)

    # Scout until the enemy is visible, then focus fire without reselecting.
    # Moving units may stage the attack as their pending action.
    seen, combat = play(root, box + '14528 order 880 976 880 976\n'
                        '14758 order 880 976 880 976\n', [14750, 14788], **view)
    assert seen[unit(31) + 9] & 2
    for i in GROUP:
        u = unit(i)
        assert word(combat, u + ATTACK) == 0x401f
        assert 0 in combat[u + ACTION:u + ACTION + 2]
    # Inspect a visible enemy. Right-clicking must not give it a move order.
    inspected, = play(root, box + '14528 order 880 976 880 976\n'
                      '14758 pick 880 976 880 976\n14770 order 816 1040 816 1040\n',
                      [14788], **view)
    assert pointer(inspected, SELECTED) == 0xff0000 + unit(31)
    assert word(inspected, unit(31) + MOVE) != 0xe0b3

    # Toggle units, add an overlapping box, then remove the lead unit.
    edit = (box + '14520 toggle 720 1168 720 1168\n'
            '14530 addbox 685 1100 765 1170\n14540 toggle 720 1104 720 1104\n')
    edited, = play(root, edit + '14553 order 816 1040 816 1040\n', [14585], **view)
    assert pointer(edited, SELECTED) == 0xff0000 + unit(34)
    assert not word(edited, unit(33) + MOVE)
    assert all(word(edited, unit(i) + MOVE) for i in (34, 36))

    # Both visible vehicles of this type, excluding nearby infantry.
    same, = play(root, box + '14523 type 720 1136 720 1136\n' + move, [14560], **view)
    assert all(word(same, unit(i) + MOVE) for i in (34, 38))
    assert not any(word(same, unit(i) + MOVE) for i in (33, 36, 37))
    army, = play(root, box + '14515 army 0 0 0 0\n' + move, [14570], **view)
    assert all(word(army, unit(i) + MOVE) for i in (*GROUP, 37, 38))
    assert not word(army, unit(31) + MOVE)

    # The portrait grid narrows the existing selection by stable unit ID.
    # A stale ID outside the current group has no effect.
    portraits = ('14502 mouse 0 153\n14508 army 0 0 0 0\n14520 filtertype 38 0 0 0\n'
                 '14535 isolate 33 0 0 0\n14550 order 816 1040 816 1040\n'
                 '14590 remove 34 0 0 0\n14608 army 0 0 0 0\n14624 isolate 36 0 0 0\n')
    filtered, removed, isolated = play(root, portraits, [14580, 14605, 14638], **view)
    assert all(word(filtered, unit(i) + MOVE) for i in (34, 38))
    assert not any(word(filtered, unit(i) + MOVE) for i in (33, 36, 37))
    assert pointer(removed, SELECTED) == 0xff0000 + unit(38)
    assert pointer(isolated, SELECTED) == 0xff0000 + unit(36)

    # Remember a group, add one more unit and save with no active selection.
    remember = (edit + '14551 setgroup 3 0 0 0\n14562 pick 720 1104 720 1104\n'
                '14574 addgroup 3 0 0 0\n14588 pick 688 1104 688 1104\n')
    blank, = play(root, remember, [14605], SAVE_AT='14602:groups.state', **view)
    assert not pointer(blank, SELECTED)
    recalled, centered, sent = play(root, '14606 recall 3 0 0 0\n14622 center 3 0 0 0\n'
                                   '14645 order 816 1040 816 1040\n', [14619, 14640, 14675],
                                   'groups.state', 14603, **view)
    assert pointer(recalled, SELECTED) == 0xff0000 + unit(33)
    assert word(centered, 0xe3ee) == 1136 - 180
    assert {word(sent, unit(i) + MOVE) for i in GROUP} == targets

    # Shift orders survive deselection and a save. Stop cancels the queue.
    route = box + move + '14540 waypoint 656 1200 656 1200\n'
    stopped, = play(root, route + '14595 stop 0 0 0 0\n', [14750], **view)
    assert all(stopped[unit(i) + ACTION] == 3 and not word(stopped, unit(i) + MOVE)
               for i in GROUP)
    route += '14550 pick 688 1104 688 1104\n'
    first, second, end = play(root, route, [14585, 14750, 15100],
                              SAVE_AT='14588:waypoints.state', **view)
    u = unit(34)
    assert not pointer(first, SELECTED) and word(first, u + MOVE) in targets
    assert word(second, u + MOVE) == 0xe5a9
    assert word(end, u + 12) // 8 == 656 and word(end, u + 10) // 8 == 1200
    restored, = play(root, route, [15100], 'waypoints.state', 14589, **view)
    assert restored[u:u+140] == end[u:u+140]

    # A ground attack-move discovers a hostile en route, kills it, then
    # resumes the original destination without another player command.
    advance = box + '14528 attackmove 944 880 944 880\n'
    marching, fighting, finished = play(root, advance, [14550, 14750, 15200], **view)
    assert not word(marching, u + ATTACK) and word(marching, u + MOVE) == 0xdbbb
    assert word(fighting, u + ATTACK) == 0x401f
    assert word(finished, unit(31) + 18) == 0
    assert word(finished, u + 12) // 8 == 944 and word(finished, u + 10) // 8 == 880
    queued = box + move + '14550 attackwaypoint 944 880 944 880\n'
    before, after = play(root, queued, [14580, 14900], **view)
    assert word(before, u + MOVE) in targets and word(after, u + ATTACK) == 0x401f
    print('Battle controls passed for selection, groups, camera, orders, combat and save/load.')


with tempfile.TemporaryDirectory() as work:
    check(Path(work))
