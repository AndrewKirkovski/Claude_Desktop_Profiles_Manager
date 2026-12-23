# Claude Studio Portable

Run multiple Claude Desktop accounts side by side on Windows. Give each profile its own icon and choose which account receives a browser sign-in or a `claude://` link.

An unofficial Windows fork of [Freenitial’s Claude Desktop Profiles Manager 1.1.0](https://github.com/Freenitial/Claude_Desktop_Profiles_Manager). This project is independent of Anthropic.

<img src="docs/profiles.png" width="596" alt="Profile manager showing Personal and Work running, Sandbox closed, and Set up links in the footer">

## What changed in Studio

| Area | Changes in this fork |
| --- | --- |
| Profile manager | Open a profile directly from its row. Use **…** for editing, icons, shortcuts and other occasional actions. The window fits the list and restores its size when you return from Sessions. |
| Link handling | The portable executable can register itself with Windows. A numbered picker asks before forwarding a link, even when only one profile is running. |
| Icons | Recolor Claude’s own artwork and add an optional letter or image. Background preview rendering caches the artwork and skips superseded changes as you drag the slider. |
| Sessions | The details pane names the selected session. **Actions** groups session commands, including deletion across profiles. |
| Updates | Studio leaves Claude Desktop’s updater alone. Upstream manager updates are disabled so they cannot overwrite the fork. |

## Get started on Windows

You need 64-bit Windows 10 version 1809 or later and [Claude Desktop](https://claude.ai/download). To build from source, install Visual Studio 2022 or newer with **Desktop development with C++**, the Windows SDK and Python 3.

```bat
build.cmd --portable
```

1. Copy **build\portable\obj\ClaudeStudio.exe** to a permanent folder. This unsigned build runs without an installer.
2. Open **ClaudeStudio.exe**. The regular Claude icon still opens your original profile.
3. Choose **New profile**, enter a name and choose a color. Click **Create profile** and sign in to the second account.
4. Use **…** on the profile row to create a shortcut or pin the profile to the taskbar.

The executable is portable. Your profiles stay on the PC. Studio uses the existing manager’s profile data, so changes you save also affect existing profiles and shortcuts.

## Choose where links open

<img src="docs/picker.png" width="476" alt="Link picker with keys 1 for Personal, 2 for Work and 3 for Sandbox, with Work focused">

Choose **Set up links** in the footer or **Settings → Set up links**. Studio registers its current executable for your Windows user and opens Default Apps. Select **Claude Studio Portable** for the **CLAUDE** link type. Windows requires you to confirm the choice.

- Press **1**, **2** or **3** to open the corresponding profile. Number keys and the numeric keypad work for up to nine profiles per page.
- Use **Page Up** and **Page Down** for more profiles, or **Esc** to cancel without forwarding the link.
- For a browser sign-in, choose the profile that started it. A suggested profile still needs confirmation.
- Try **Settings → Preview picker** to practice without sending a link.

If you move the executable, run **Set up links** again. Before removing it, switch **CLAUDE** to another handler in Windows Default Apps.

## Customize a profile icon

<img src="docs/editor.png" width="449" alt="Icon studio showing a purple Claude icon with a blue circular W badge, a white border and the size slider at 46 percent">

Choose **… → Icon studio**. Select a color or **Original**, then choose **None**, **Letter** or **Image**. Leave the letter blank to use the profile initial. The letter background has its own palette.

Adjust the overlay from 25% to 70%, choose a circle or squircle, and toggle the white border and shadow. Click **Apply**. When editing from a profile form, save that form too.

Screenshots show the native Studio 1.3.4 windows with sample profiles.

## What stays separate

- Each Desktop profile has its own sign-in, history and Desktop settings. The original uses `%APPDATA%\Claude`. Additional profiles use `%APPDATA%\Claude-<name>`. Renaming a profile leaves its folder in place.
- Claude Code normally shares `%USERPROFILE%\.claude` across Desktop profiles. Studio does not automatically create separate CLI accounts.
- Cowork can run in only one profile at a time because its virtual machine is shared.
- A Claude Desktop update can close all profiles. Watchers attempt to reopen them afterward. Windows can also reopen the original profile.

## Troubleshooting and development

| Symptom | What to check |
| --- | --- |
| The browser opens Claude directly | Check the **CLAUDE** association in Windows Default Apps. Verify that the selected app is **Claude Studio Portable**. |
| A profile stays signed out | Start sign-in again from that profile and select it in the picker. |
| A shortcut points to a missing profile | Recreate it from the current profile’s **…** menu. |
| A launch fails | Check `%LOCALAPPDATA%\Claude Desktop Profiles Manager\claude-desktop-profiles-manager.log`. |

`build.cmd --portable` runs windowless checks, including icon rendering and simulated protocol registration. Interactive fixtures require a verified inactive desktop. Exit code 125 means isolation was unavailable.

[Build notes](BUILD.md) · [Routing and storage](docs/HOW-IT-WORKS.md) · [Icon and picker guide](docs/Icon-studio.md)

## Credits and licensing

Based on [Freenitial’s manager](https://github.com/Freenitial/Claude_Desktop_Profiles_Manager), with earlier work by [ai-multi-instance](https://github.com/Zoltak-Dev/ai-multi-instance), [claude-desktop-clone](https://github.com/vodongha/claude-desktop-clone) and [claude-windows-multiprofile](https://github.com/fredless/claude-windows-multiprofile).

The upstream [LICENSE](LICENSE) includes separate terms for the Taskbar Module. Enterprise or commercial use beyond evaluation requires a paid license from [Freenitial](mailto:freenitial@gmail.com).
