# Help Files

DROD's internal help files are `.html` files, stored in language-spefic subdirectories in the `Data/Help` directory.

## Supported tags

The HTML parser used by DROD for displaying help files supports the following HTML tags:

```
body, title, a, b, i, u, br, h1, h2, h3, hr, img, p, ul, ol, li, td, tr, table
```

## Localization

## Required files

DROD hardcodes specific help files to be loaded when accessing the help from specific locations. The following table is a list of the files the game expects to exists.

|File name|Location|
|---|---|
|contents.html|Main menu. This file is also the fallback when another file cannot be loaded|
|chatscreen.html|CaravelNet Chat screen|
|demos.html|**TSS:** Demos screen|
|editroom.html|Room editor|
|editselect.html|Main editor screen|
|quickstart.html|Game screen|
|advice.html|**TSS:** When leaving game screen, after spending a long time in a room in an offical hold demo|
|holdselect.html|Hold selection screen|
|modscreen.html|Style management screen|
|restore.html|Restore screen|
|settings.html|Settings screen|
|standalone/demoplayback.html|**TSS:** Demo playback screen|