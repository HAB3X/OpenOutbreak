# The English pictures' fonts

`tools/bh_pictures.py` draws the English into the games' pictures in these fonts. They ship with every download, so the
English patch is built the same way on macOS, Windows and Linux. Until 2026-12-01 the builder used macOS's own fonts, which
other systems don't have and which can't be shipped; each name below stands for the Mac font it replaced, chosen side by side
on the real pictures.

| Name in pictures.toml | File (weight used) | Replaces | Licence | Source |
|---|---|---|---|---|
| `arial`, `unicode` (the arrows) | Arimo-Variable.ttf (Bold) | Arial Bold, Arial Unicode | SIL OFL 1.1, OFL-Arimo.txt | https://github.com/google/fonts/tree/main/ofl/arimo |
| `arialnarrow` | ArchivoNarrow-Variable.ttf (Bold) | Arial Narrow Bold | SIL OFL 1.1, OFL-ArchivoNarrow.txt | https://github.com/google/fonts/tree/main/ofl/archivonarrow |
| `din` | BarlowCondensed-Bold.ttf | DIN Condensed Bold | SIL OFL 1.1, OFL-Barlow.txt | https://github.com/google/fonts/tree/main/ofl/barlowcondensed |
| `avenir` | NunitoSans-Variable.ttf (SemiBold) | Avenir Next Demi Bold | SIL OFL 1.1, OFL-NunitoSans.txt | https://github.com/google/fonts/tree/main/ofl/nunitosans |
| `helvetica` | Inter-Variable.ttf (Regular) | Helvetica Neue | SIL OFL 1.1, OFL-Inter.txt | https://github.com/google/fonts/tree/main/ofl/inter |

The variable fonts are read at the named weight with Pillow (FreeType), as Google Fonts publishes them (downloaded
2026-12-01). `fredoka` and `luckiest` are the runtime's own (`ps2-native-runtime/runtime/fonts`).
