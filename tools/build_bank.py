r"""Builds src\bank.h (the songs' Wwise bank) and src\songs.h from the game's files.

    python build_bank.py <game folder>

The main menu posts the event main_menu_music (interface.bnk_pc): some reset actions, a looping
streamed song on the menu music bus, and a looping silence whose bus ducks other sounds. For
every radio song the bank has
    sound    a copy of the menu song: the radio song's media, played once
    silence  a copy of the silence, looped for the length of the song (an endless one would keep
             the event playing, and the menu starts its music again only when nothing plays)
    actions  copies of the two play actions
    event    MENUSONG_<cue> = main_menu_music with those two actions
Media ids are looked up globally, so no audio is copied. The new sounds have the same parent as
the originals (2D, same settings), a switch container in interface.bnk_pc: a sound that is loaded
finds its parent by id and adds itself to it. The same goes for its bus, and for the actions of
an event.
"""
import os
import re
import struct
import sys

from vpp_tool import read_pack

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def fnv(s):
    """Wwise's hash of a name (FNV-1, 32 bits, lower case)"""
    h = 2166136261
    for c in s.lower().encode():
        h = (h * 16777619) & 0xffffffff
        h ^= c
    return h


RADIO_SWITCH = 741009147
EVENT = fnv('main_menu_music')
SONG, SILENCE = 0x0177C75A, 0x386108BC
SILENCE_MS = 500
UI_SFX = 0xD46667BB
VOL, PARENT, LOOP_FROM_END = 31, 23, 6
RADIO_DB = -4.0                      # usual volume of a radio song; differences from it are kept
STATIONS = [('krhyme_radio', 'K-RHYME'), ('genx_radio', 'GENX'), ('k12_radio', 'K12'),
            ('krunch_radio', 'KRUNCH'), ('kabron_radio', 'KABRON'), ('the_mix_radio', 'THE MIX'),
            ('klassic_radio', 'KLASSIC'), ('adult_swim_radio', 'ADULT SWIM')]
DEFAULT_ON = {'KRHYME_KANYE_WEST___POWER', 'KRHYME_FREEWAY___THROW_YOUR_HANDS_UP',
              'KRHYME_SEAN_PRICE___BOOM_BYE_YEAH', 'KRHYME_KURUPT___IM_BURNT',
              'KRHYME_WALE___MIRRORS', 'KRHYME_BLAKROC___DONE_DID_IT'}


def game_files(game, pack, names):
    path = os.path.join(game, 'packfiles', 'pc', 'cache', pack)
    files = {n.lower(): d for n, d in read_pack(path)[1]}
    return [files[n] for n in names]


def chunks(b):
    o = 0
    while o + 8 <= len(b):
        size = struct.unpack_from('<I', b, o + 4)[0]
        yield b[o:o + 4], b[o + 8:o + 8 + size]
        o += 8 + size


def objects(bank):
    """[(type, id, body)] in bank order"""
    d = next(d for tag, d in chunks(bank) if tag == b'HIRC')
    out, o = [], 4
    for _ in range(struct.unpack_from('<I', d)[0]):
        t, size, i = struct.unpack_from('<BII', d, o)
        out.append((t, i, d[o + 9:o + 5 + size]))
        o += 5 + size
    return out


def switch_cues(b):
    """{switch value: [sound ids]} of the RADIO_SONGS switch container"""
    o = b.index(struct.pack('<I', fnv('RADIO_SONGS'))) + 4 + 5
    o += 4 + 4 * struct.unpack_from('<I', b, o)[0]
    n, o = struct.unpack_from('<I', b, o)[0], o + 4
    cues = {}
    for _ in range(n):
        value, k = struct.unpack_from('<II', b, o)
        cues[value] = struct.unpack_from('<%dI' % k, b, o + 8)
        o += 8 + 4 * k
    return cues


def station_songs(game):
    """[(cue, length ms, station, on by default)]; the song lists hold every <Info> with <Buyable>"""
    out, seen = [], set()
    tables = game_files(game, 'misc_tables.vpp_pc', [f + '.xtbl' for f, _ in STATIONS])
    for (f, label), t in zip(STATIONS, tables):
        t = t.decode('latin1')
        t = t[:t.index('</Table>')]
        for info in re.findall(r'<Info>(.*?)</Info>', t, re.S):
            if '<Buyable>' not in info:
                continue
            cue = re.search(r'<Cue>([^<]+)</Cue>', info).group(1).strip()
            ms = int(re.search(r'<Length>(\d+)</Length>', info).group(1))
            if cue not in seen:
                seen.add(cue)
                out.append((cue, ms, label, cue in DEFAULT_ON))
    return out


def ui_switch(b):
    """-> dict(kids_at, kids, rest) of the UI_SFX switch container"""
    g = b.index(struct.pack('<I', UI_SFX))
    k = g + 4 + 5
    n = struct.unpack_from('<I', b, k)[0]
    kids = list(struct.unpack_from('<%dI' % n, b, k + 4))
    return k, kids, b[k + 4 + 4 * n:]


def build(game):
    full, = game_files(game, 'sounds.vpp_pc', ['interface.bnk_pc'])
    radio, = game_files(game, 'soundboot.vpp_pc', ['radio_misc.bnk_pc'])
    found = station_songs(game)
    objs = objects(full)
    by = {i: (t, b) for t, i, b in objs}
    order = [i for _, i, _ in objs]
    robjs = {i: (t, b) for t, i, b in objects(radio)}
    cues = switch_cues(robjs[RADIO_SWITCH][1])

    song, sil = by[SONG][1], by[SILENCE][1]
    parent = struct.unpack_from('<I', song, PARENT)[0]
    assert len(song) == 99 and struct.unpack_from('<f', song, VOL)[0] == -17.0
    assert struct.unpack_from('<h', song, len(song) - LOOP_FROM_END)[0] == 0
    assert struct.unpack_from('<h', sil, len(sil) - LOOP_FROM_END)[0] == 0
    acts = list(struct.unpack_from('<7I', by[EVENT][1], 4))
    target = {a: struct.unpack_from('<I', by[a][1], 4)[0] for a in acts}
    a_song = next(a for a in acts if target[a] == SONG)
    a_sil = next(a for a in acts if target[a] == SILENCE)

    used = set(by) | set(robjs)
    sounds, actions, events, songs = [], [], [], []

    def new_id(name):
        i = fnv(name)
        assert i not in used, name
        used.add(i)
        return i

    # The sounds get consecutive ids in the narrowest gap between the parent's children that fits,
    # where another mod's (hashed) id is very unlikely to be.
    kids0 = ui_switch(by[parent][1])[1]
    room = 2 * len(found) + 64
    gap = min((b - a, a) for a, b in zip(kids0, kids0[1:]) if b - a > room)
    base = gap[1] + 32
    assert not any(base <= i < base + room for i in used)

    for cue, ms, label, on in found:
        ids = cues.get(fnv(cue))
        if not ids or len(ids) != 1 or len(robjs[ids[0]][1]) != 99:
            print('left out (no plain radio sound):', cue)
            continue
        rs = robjs[ids[0]][1]
        assert rs[:8] == song[:8], cue                    # Vorbis, streamed
        s = bytearray(song)
        s[8:16] = rs[8:16]
        struct.pack_into('<f', s, VOL, -17.0 + struct.unpack_from('<f', rs, VOL)[0] - RADIO_DB)
        struct.pack_into('<h', s, len(s) - LOOP_FROM_END, 1)
        q = bytearray(sil)
        struct.pack_into('<h', q, len(q) - LOOP_FROM_END, max(1, ms // SILENCE_MS))
        n = {k: new_id('menusong_%s_%s' % (k, cue)) for k in ('play', 'playsilence')}
        n['sound'], n['silence'] = base + len(sounds), base + len(sounds) + 1
        ev = new_id('MENUSONG_' + cue)
        sounds += [(2, n['sound'], bytes(s)), (2, n['silence'], bytes(q))]
        for a, key, tgt in ((a_song, 'play', 'sound'), (a_sil, 'playsilence', 'silence')):
            b = bytearray(by[a][1])
            struct.pack_into('<I', b, 4, n[tgt])
            actions.append((3, n[key], bytes(b)))
        sub = {a_song: n['play'], a_sil: n['playsilence']}
        events.append((4, ev, struct.pack('<8I', 7, *[sub.get(a, a) for a in acts])))
        songs.append((cue, ev, label, on))

    # Only new objects: a sound finds its parent and its bus by id when it loads, an event its actions.
    hirc = sounds + actions + events
    d = struct.pack('<I', len(hirc)) + b''.join(struct.pack('<BII', t, len(b) + 4, i) + b for t, i, b in hirc)
    head = struct.pack('<6I', 0x35, new_id('menusongs'), 0, 0, 0, 0)
    out = b'BKHD' + struct.pack('<I', len(head)) + head + b'HIRC' + struct.pack('<I', len(d)) + d
    with open(os.path.join(ROOT, 'src', 'bank.h'), 'w', newline='\n') as f:
        f.write('// Generated by tools\\build_bank.py.\n#pragma once\n'
                'alignas(16) static const unsigned char BANK[] = {\n')
        for o in range(0, len(out), 32):
            f.write(','.join(map(str, out[o:o + 32])) + ',\n')
        f.write('};\n')
    with open(os.path.join(ROOT, 'src', 'songs.h'), 'w', newline='\n') as f:
        f.write('// Generated by tools\\build_bank.py.\n#pragma once\n'
                'struct Song { const char* cue; unsigned event; const char* station; bool on; };\n'
                'static const Song SONGS[] = {\n')
        for cue, ev, label, on in songs:
            f.write('    {"%s", 0x%08X, "%s", %s},\n' % (cue, ev, label, 'true' if on else 'false'))
        f.write('};\n')
    assert {s[0] for s in songs if s[3]} == DEFAULT_ON
    print('%d songs, %d on by default, bank %d bytes' % (len(songs), sum(s[3] for s in songs), len(out)))
    return songs


if __name__ == '__main__':
    if len(sys.argv) == 2:
        build(sys.argv[1])
    else:
        raise SystemExit(__doc__)
