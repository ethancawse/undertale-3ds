# undertale-3ds

![Contributions welcome](https://img.shields.io/badge/contributions-welcome-yellow?style=for-the-badge)

An unofficial fan port of UNDERTALE to the Nintendo 3DS.

**LOOKING FOR PLAYTESTERS: If you are interested in playing the port early and own a copy of the game, please reach out to 3lit3hax on Discord.**

> **Not released yet. There is nothing to download and play at the moment.**
>
> **The first release (UNDERTALE beta 1.0) is close, but it doesn't have a date yet.**

## Status

UNDERTALE beta 1.0: The last few weeks have been very busy. Asriel and Asgore didn't run well enough (not at 30fps), so the renderer needed to be rewritten for dual-screen battles. The base version of the game has been ready for several weeks; these additions only affect optional 3DS features, like 3DS mode (a toggle that contains adapted fights built specifically for the 3DS).

That renderer is finished, and Asriel, Asgore and Omega Flowey now have their full dual-screen versions. What's left is bug fixes, some speed work on the Old models and final testing.

DELTARUNE: In progress. Chapters 1-5 will be prioritized after UNDERTALE releases.

## Known issues

- A few of the heaviest boss fights can still drop a few frames on Old models in 3DS mode.
- Small visual bugs in some 3DS mode fights.

## Recently fixed

- If a save slot ends up empty or cut short, the game now goes back to its backup.
- If the SD card can't take a SAVE, the game now says so.
- Doors and the start of battles load faster on Old models.
- Stylus taps on the SAVE menu and in elevators now register.
- The battle trackpad works while an enemy is talking.
- Omega Flowey's hands and warning lines now reach all the way down the bottom screen in 3DS mode.
- Some sprites had a dim pixel at their edge.
- Some sounds could be cut short.

## Supported consoles (Every model)

- New 3DS, New 3DS XL, New 2DS XL, 3DS, 3DS XL, 2DS

## Requirements

- UNDERTALE 1.08 for PC, from Steam or GOG
- A 3DS that can run homebrew, and an SD card

## How to install

Installation instructions will be added when beta 1.0 releases.

## Building from source

You need your own copy of UNDERTALE 1.08 from Steam or GOG, and:

- [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `3ds-dev`, `3ds-libvorbisidec` and `3ds-libogg`
- [makerom](https://github.com/3DSGuy/Project_CTR/releases) 0.18.4 and bannertool 1.2.3 on the path, for the .cia
- Python 3.11 or later with numpy and Pillow
- gcc or clang for your computer

From the source folder, in a devkitPro shell:

```
export CTRPORT_RELEASE_SOURCE_URL=https://github.com/ethancawse/undertale-3ds/tree/$(git rev-parse HEAD)
platform/3ds/build.sh undertale o3ds openh264=off smalltext publish data=/path/to/UNDERTALE
```

Use `n3ds` instead of `o3ds` for New models. The .3dsx and .cia end up in `build/3ds-undertale-o3ds-publish`. They contain data from your game, so please don't share them.

## FAQ

**Is this piracy?**
No. There are no game assets in this repo.

**What about DELTARUNE?**
Coming after beta 1.0's release, with initial n3ds/n2ds support (older console support will require a significant amount of work, so it will take some time, especially chapters 3-5).

**Something looks or plays differently from the PC version.**
Please open an issue. This port was designed to be 1:1 to the original game. If there are any inconsistencies, please let me know!

## How it was made

Most of the code was written with AI models (mainly Claude) under my supervision and direction.

## Who am I?

I'm Ethan. I'm 21 and in my 4th year of Computer Science at UWO (the University of Western Ontario).

I've always loved UNDERTALE and DELTARUNE, and other ports that exist are less performance-oriented, so I figured "why not build the definitive way of playing the game?"

My goals and values for this port were relatively straightforward: keep the game 1:1 pixel identical with the PC version where possible, have high performance (30fps in every fight with 0 visible stuttering or frame drops), offer unique 3DS quality-of-life features, and just generally have it be an amazing, uncompromising experience.

Yes, AI wrote most of the code in this port, and I cannot (and will not try to) change how you might feel about this. All that I will say is I have poured countless hours of my own time into this, and I wouldn't let the fact that it's largely AI-assisted taint your view on the overall experience that the port offers.

If you give it a go and it doesn't live up to your expectations, please pass on any suggestions/improvements you might have. I always appreciate feedback in any form. My Discord is 3lit3hax.

This genuinely was a blast to make, and I am extremely proud of how the game runs and feels on both new and old consoles.

## Credits

- UNDERTALE by Toby Fox.
- Engine: a fork of [Butterscotch](https://github.com/ButterscotchRunner/Butterscotch), used under the GNU AGPL v3. Modified from Butterscotch, 2026.
- devkitPro, libctru and citro3d.
- Other libraries: see [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).

## Disclaimer

Unofficial fan project, not affiliated with or endorsed by Toby Fox, Fangamer, YoYo Games or Nintendo. UNDERTALE is a trademark of Toby Fox. Nintendo 3DS is a trademark of Nintendo.

## Licence

GNU Affero General Public License v3. See [LICENSE](LICENSE).
