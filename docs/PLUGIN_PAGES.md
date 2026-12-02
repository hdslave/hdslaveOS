# Plug-in page files

Melodee shows a plug-in's parameters on the MPC Sample in pages of rows of
three, one row on **K1**–**K3** at a time. Without a page file the pages come
from the plug-in itself: its CLAP remote-controls pages, an MPC skin's Q-Link
tabs, its parameter groups, else its list. A page file sets the pages by
hand: which parameters, in which order, their names on the cards, a picture
above the row, and a skin with the maker's own art.

The format and its reference are in the Sample Plugin SDK (MIT), the
submodule `sdk/sample-plugin-sdk`:

- Reference: [Plug-in page files](https://github.com/keremimo/sample-plugin-sdk/blob/main/docs/page-files.md)
- An example with a skin: [examples/page-skin](https://github.com/keremimo/sample-plugin-sdk/blob/main/examples/page-skin)

## Where Melodee looks

At load, the first file that is for the plug-in wins:

1. The SD card: `Melodee/Plugin Pages/`, any `.json` file in it (read in name
   order). Use this to change pages for a plug-in you have.
2. The plug-in's own package:

   | Format   | Place                                                   |
   |----------|---------------------------------------------------------|
   | VST3     | `<name>.vst3/Contents/Resources/sample-pages.json`      |
   | LV2      | `<name>.lv2/sample-pages.json`                          |
   | MPC      | `sample-pages.json` beside `plugin.json` or `plugin-meta.xml` |
   | CLAP     | `<name>.sample-pages.json` beside `<name>.clap`         |
   | VST2     | `<name>.sample-pages.json` beside `<name>.so`           |

   Files named `melodee-pages.json` in the same places, and files with
   `"melodee-pages": 1`, Melodee's first names, are read the same.
3. Melodee's own files, for plug-ins whose makers ship none (Neural Amp
   Modeler).

A file that is not for the plug-in is passed over. When a file on the card or
in a package cannot be used, Melodee writes the reason in
`Melodee/Plugin Pages/problems.txt` (when that folder is on the card), a line
each, and goes on to the next source. Reload the plug-in (pick it again, or
reopen the project) after changing a file.

## In Melodee

- Without a picture in the file, Melodee draws an envelope or a filter where a
  page holds parameters named that way (attack, decay, sustain and release of
  one prefix; a cutoff with a resonance).
- A skinned page keeps Melodee's **B1**–**B3**, MENU, notices and questions
  and the page dots at the top right. On the controls **K1**–**K3** turn,
  Melodee adds only a white dot where the pot sits until it reaches the
  value, the fader mark while the fader drives one, and the Shift mark while
  Shift reaches its second parameter.
- Settings > SCREEN > **Plug-in screens** turns every skin off.
