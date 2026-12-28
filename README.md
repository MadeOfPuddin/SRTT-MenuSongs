# SRTT Menu Songs

Radio songs in the main menu of **Saints Row: The Third** (Steam or GOG,
DX10/DX11 mode), like in Saints Row 2.

The menu plays six songs from K-Rhyme in random order, among them Kanye West's
"Power". When a song ends, the next one starts by itself.

- All 138 songs of the game's radio stations can be used. The ini has a line
  for each.
- If you like, choose the song that plays first, or a fixed order.
- No song repeats until all have played.
- The songs are the game's own, so the download is small.
- No game file is changed.

## Requirements

- Saints Row: The Third (the original, not Remastered), Steam or GOG version,
  started in **DX10/DX11 mode** (`SaintsRowTheThird_DX11.exe`). In DX9 mode
  the plugin does nothing.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader)
  (`dinput8.dll` in the game folder).

No other mod is needed.

## Installation

1. Install the Ultimate ASI Loader: put its `dinput8.dll` in the game folder,
   next to `SaintsRowTheThird_DX11.exe`.
2. Copy `MenuSongs.asi` from `game_folder\` in this download into the game
   folder.
3. Start the game. This also creates `MenuSongs.ini`.

`MenuSongs.asi` can also be in the ASI loader's `scripts\` or `plugins\`
folder. Its ini and log are written next to it.

## Settings

Restart the game after changing `MenuSongs.ini`.

| Setting | Meaning |
|---|---|
| `Enabled` | `1` = radio songs, `0` = the game's own menu music |
| `FirstSong` | The song that plays first after starting the game. Empty = a random one, or with `Shuffle=0` the first of the list. |
| `Shuffle` | `1` = random order, `0` = in the order of the list |

Below `[Songs]`, every radio song has a line, sorted by station: `1` = plays
in the menu, `0` = doesn't. These six are on at first:

| Line in the ini | Song |
|---|---|
| `KRHYME_KANYE_WEST___POWER` | Kanye West - Power |
| `KRHYME_BLAKROC___DONE_DID_IT` | BlakRoc - Done Did It |
| `KRHYME_FREEWAY___THROW_YOUR_HANDS_UP` | Freeway - Throw Your Hands Up |
| `KRHYME_KURUPT___IM_BURNT` | Kurupt - I'm Burnt |
| `KRHYME_SEAN_PRICE___BOOM_BYE_YEAH` | Sean Price - Boom Bye Yeah |
| `KRHYME_WALE___MIRRORS` | Wale - Mirrors |

For example, to always start with "Power", set
`FirstSong=KRHYME_KANYE_WEST___POWER`. The first song can also be one that is
off below `[Songs]`. Then it only plays once, at the start.

To go back to the first settings, delete `MenuSongs.ini` and start the game.

## Good to know

- Only songs that come with the game can be used, not your own files or
  stations added by other mods.
- The music of the co-op lobby stays as it is.

## Troubleshooting

Look at `MenuSongs.log`, next to the `.asi`:

| Log says | Meaning |
|---|---|
| `playing ...` | The song that was started. |
| `FirstSong=...: no such song` | The name isn't in the list below `[Songs]`. Copy it from there. |
| `the songs can't be loaded ...`, `loading the songs takes too long ...` or `songs don't play ...` | Something went wrong, so the game's own menu music plays. Please report it with the log. |
| `not the supported SaintsRowTheThird_DX11.exe` | The game runs in DX9 mode, or it's another version of the game. |

No log at all means the ASI loader didn't load the plugin. Check that
`dinput8.dll` is the Ultimate ASI Loader and sits next to the exe.

## Uninstalling

Delete `MenuSongs.asi`, `MenuSongs.ini` and `MenuSongs.log`. Saves are not
affected.

## Building from source

Needs Visual Studio 2022 (or its Build Tools) with the C++ x86 tools. The
other two steps need Python 3.

```
build.bat                -> build\MenuSongs.asi
build.bat test           -> also builds and runs the offline checks
python make_release.py   -> builds, then dist\SRTT-MenuSongs_v<version>\ and its .zip
python tools\build_bank.py "<game folder>"   -> src\bank.h and src\songs.h again
```

How it works is described in the header comments of `src\MenuSongs.cpp` and
`tools\build_bank.py`. The songs that are on at first are `DEFAULT_ON` in
`build_bank.py`.

## License

MIT, see [LICENSE](LICENSE).

Made by MadeOfPuddin with Claude. Ideas, direction and in-game testing by MadeOfPuddin.
