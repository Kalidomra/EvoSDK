# Launch another Evo app

For starting an emulator by selecting a ROM, see
[Evo emulator folders and Emulator.cfg](EMULATORS.md).

Native launchers such as HamsterOS can start another local SD game without
opening the browser. Install firmware advertising `EVO_NATIVE_LAUNCH_EVO`.
Start the launcher from an ordinary SD file. The service is unavailable
to emulators, network launches, ZIP members and older firmware.

## Choose where the player goes next

Include `evo.h` for these helpers. Pick **one** call per launch.

| Call | After the game exits normally |
| --- | --- |
| `launch_evo(path)` | Show the EvoSD browser |
| `launch_evo_and_return(path)` | Start a fresh copy of the current launcher |
| `launch_evo_return(path, "/Evo Games/HamsterOS/HamsterOS.evo")` | Start the specified SD app |

With the raw `evo_api.h` table, check availability before reading the
appended callbacks. The following function returns false only on rejection.
Save the launcher's selected item and close any save file before calling.

```c
bool start_game(const EvoAPI_t *api, const char *path, bool return_here)
{
    if (!evo_api_has_launch_evo(api)) return false;
    if (return_here) return api->launch_evo_return(path, "");
    return api->launch_evo(path);
}
```

An empty return string selects the running launcher, even if renamed.
A null return pointer chooses the browser. A nonempty return path may
name a different application. The target and explicit return paths must be
absolute SD filenames such as `/Evo Games/HelloEvo/HelloEvo.evo`. Use
forward slashes, at most 254 path bytes and a case-insensitive .evo suffix.
Drive prefixes, empty components, dot traversal and directories are invalid.
Pass the .evo launcher of a flash game and keep its companions beside it.

The firmware checks both file entries and sizes (2 bytes through 448 KiB)
before leaving the caller. A rejected request returns false with the caller
and any previous return destination intact. An accepted request never
returns to the calling instruction. The firmware ends the current session,
closes handles, clears game RAM and starts the next app with its own files
and API table. The launched game needs no special return code.

Returning from the entry point, returning false from game_frame or using
exit_app starts the saved destination once. This is a cold relaunch. A
new launch replaces the previous return choice. There is no call stack.
A forced MENU exit or app fault cancels the return. If loading fails after
the original app has exited, recovery goes to the browser.

## Console test

Copy both folders under `Evo Games` from the test ZIP to the SD card.
The full SDK ZIP places them under `SD/Evo Games`. Keep these paths.

- `/Evo Games/LaunchTest/LaunchTest.evo`
- `/Evo Games/LaunchChild/LaunchChild.evo`

Alternatively, from the SDK root, substitute the cartridge's IP address.

```sh
python evo.py upload LaunchChild --replace --ip 192.168.1.42
python evo.py run LaunchTest --ip 192.168.1.42
```

Start **LaunchTest**. Use Up or Down, then Fire. The child shows a moving
frame counter. Release Fire before pressing it again.

1. **Return to this launcher**. Press Arm in the child. LaunchTest should
   restart. Press Arm there to confirm the return was consumed.
2. **Return to Evo menu**. Exit the child with Fire. The browser should open.
3. **Explicit launcher path**. Exit the child with Fire. LaunchTest should
   restart from its fixed path.
4. **Test missing file**. Leave Absent.evo absent. The launcher should show
   PASS and stay interactive.
5. Launch with the first option and hold MENU in the child for a forced
   exit. Confirm the browser opens directly.

LAUNCH API UNAVAILABLE means the current launch does not expose the service.
Desktop preview checks this fallback. Use a console for actual transitions.
