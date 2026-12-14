<h1 align="center">Neon Usage Limit for Claude</h1>

<p align="center">
  <b>Your Claude usage limits as a small neon panel in the Windows 11 taskbar.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Windows-11-22E6FF" alt="Windows 11">
  <img src="https://img.shields.io/badge/designs-8-FF3FA4" alt="8 designs">
  <a href="#license"><img src="https://img.shields.io/badge/license-Apache%202.0%20%2B%20Commons%20Clause-53FF9A" alt="License: Apache 2.0 with Commons Clause"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a> • <a href="#designs">Designs</a> • <a href="#colors">Colors</a> • <a href="#settings">Settings</a> • <a href="#troubleshooting">Troubleshooting</a>
</p>

<p align="center">
  <img src="docs/designs.gif" alt="All eight designs: Medium, Large, Digital, Small, Rings, City, Tubes and Batteries">
</p>

Neon Usage shows how much of your 5-hour and 7-day limits you have used, so you don't have to open Claude to check. It sits in the free space of your taskbar and gets its numbers from Claude Code.

## Features

- **Eight designs:** from two narrow columns to a tiny city that lights up
- **Your colors:** choose a neon color for each bar
- **Warnings:** orange from 75% and red from 90%, or always your own colors
- **Reset times:** hover over the panel to see when each limit resets
- **No tokens:** refreshing doesn't count toward your limits
- **Light:** a single EXE, no installer, no admin rights, English and German

## Designs

Right-click the panel and choose **Design**.

| Design        | What it shows                                                                 |
| ------------- | ----------------------------------------------------------------------------- |
| **Small**     | Two columns, about as narrow as an app icon. Left is 5 hours, right is 7 days |
| **Medium**    | Two bars with percentages. This is the standard                               |
| **Large**     | Like Medium, plus the time until each reset                                   |
| **Rings**     | Two gauges that fill up clockwise                                             |
| **Tubes**     | Glowing liquid that rises, with waves and bubbles                             |
| **City**      | More windows light up the more you use                                        |
| **Batteries** | What is **left** instead of what is used                                      |
| **Digital**   | Large numbers that are easy to read                                           |

If the taskbar runs out of space, the panel switches to Small until there is room again.

The panel is transparent, so only the neon parts float on your taskbar. On a light taskbar it gets a dark background, so the numbers remain readable. Under **Background** you can choose dark or transparent yourself.

## Colors

<img src="docs/colors.png" alt="The panel in four color pairs, and with the orange and red warning colors">

Each bar has its own color menu with nine neon colors and **Custom color…** for any other. **Default colors** brings back cyan and violet.

The warning colors replace your own from 75% and 90%. To keep your colors at all times, turn off **Warning colors** in the menu.

## Info card

<img src="docs/card.png" width="310" alt="Info card with the usage and reset time of both limits">

Hover over the panel to see both limits, their reset times and how old the numbers are.

## Requirements

- Windows 11, 64-bit
- [Claude Code](https://claude.com/claude-code), signed in with a Claude subscription. API keys have no 5-hour and 7-day limits to show

## Getting started

1. Download `NeonUsage.exe` from the **Releases** section of this repository.
2. Put it in a permanent folder you can write to, for example `C:\Tools\NeonUsage`. Settings are stored next to it.
3. Start it. The panel appears to the left of the system tray.
4. Right-click it to choose a design, colors and a position.

The EXE is not signed, so Windows may show a warning on first start. You can also [build it yourself](#build-from-source).

To start it with Windows, press `Win + R`, enter `shell:startup` and put a shortcut to the EXE there.

**To update**, quit Neon Usage, replace the EXE and start it again. Your settings stay.

**To remove it**, quit it and delete the EXE and `NeonUsage.ini`.

## Controls

| Action      | Result                           |
| ----------- | -------------------------------- |
| Hover       | Info card                        |
| Left click  | Refresh the numbers              |
| Right click | Menu                             |
| Ctrl + drag | Move the panel along the taskbar |

| Setting              | Values                                                                                                                  |
| -------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `design`             | `small`, `medium`, `large`, `rings`, `tubes`, `city`, `batteries`, `digital`                                            |
| `color5h`, `color7d` | Colors as hex values, default `22E6FF` and `A46BFF`                                                                     |
| `warn`               | `0` always keeps your own colors                                                                                        |
| `warnAt`, `alertAt`  | Percent for orange and red, default `75` and `90`                                                                       |
| `minutes`            | Minutes between refreshes, default `5`. `0` only reads what Claude Code stores itself                                   |
| `claudePath`         | Path to `claude.exe` if it isn't found automatically                                                                    |
| `anchor`             | `after_left`, `left_edge`, `before_start`, `after_apps`, `before_tray`                                                  |
| `margin`             | Space above and below in pixels. A larger value makes the panel smaller                                                 |
| `autoShrink`         | `0` keeps your design even when space is tight                                                                          |
| `backdrop`           | `auto` is transparent on a dark taskbar and dark on a light one. Or a fixed background opacity in percent, `0` to `100` |
| `glow`               | Strength of the neon light in percent, `0` to `200`                                                                     |
| `infoCard`           | `0` turns off the info card                                                                                             |
| `fps`                | Frames per second, `2` to `30`, default `12`                                                                            |
| `language`           | `auto`, `de`, `en`                                                                                                      |

## How it works

- **Numbers:** Claude Code stores your usage in `~/.claude.json`. Neon Usage reads the percentages and reset times from there.
- **Refreshing:** every few minutes it runs Claude Code's own command `claude -p /usage`, which updates these numbers. While no Claude Code session is running, it does this at most every 30 minutes.
- **Taskbar:** the panel is a separate window above the taskbar. It does not modify Explorer, and it uses free space instead of pushing icons aside.

## Privacy

- Neon Usage sends nothing to the internet itself. Only Claude Code contacts Anthropic when it refreshes the numbers.
- It does not read your credentials, prompts or projects.
- To find Claude Code, it looks at the list of running sessions in `~/.claude/sessions`.
- To find free space, it reads the position of the buttons in your taskbar.
- It only writes its own settings file, `NeonUsage.ini`, and creates an empty folder for the refresh command in your temp folder.

## Build from source

You only need this if you want to change the program. You need [Python 3](https://www.python.org) and [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), a free C++ compiler:

```powershell
winget install MartinStorsjo.LLVM-MinGW.UCRT
```

Open a new terminal in the project folder, then run:

```powershell
python build.py
```

The result is `dist\NeonUsage.exe`.

| Path                  | Content                                                                  |
| --------------------- | ------------------------------------------------------------------------ |
| `src/`                | C++ source, comments in German                                           |
| `src/4_designs.cpp`   | All designs. To add one, write a drawing function and add it to the list |
| `settings.py`         | All settings                                                             |
| `docs/make_images.py` | Renders the images on this page, needs `pip install pillow`              |

## Troubleshooting

- **It shows `--`:** there are no current numbers yet, or a limit has just been reset. Click the panel and wait a few seconds.
- **The numbers are gray:** they are old. Click to refresh, and check that Claude Code is signed in.
- **"Claude Code not found":** enter the path to `claude.exe` as `claudePath` in `NeonUsage.ini`.
- **Clicking changes nothing:** if the numbers are less than about a minute old, Claude Code may return the same ones.
- **The panel is in the wrong place:** choose another **Position**, or **Position → Reset offset**.
- **It disappears:** it hides while an app is in fullscreen. Set `hideFullscreen=0` to change that.

## License

© 2026 NXKED. [Apache License 2.0 with the Commons Clause](LICENSE): you may use, change and share this project for free, also at work, but you may not sell it.

This is an unofficial project and is not affiliated with or endorsed by Anthropic.
