# Karaoke

This is a simple project to create a video that will indicate visually when
the displayed text will be "active" and also how long the text will be shown.
This is a little different from ASS subtitle display though it should be
possible to replicate this project with ASS subtitles.

Presently this project is incomplete and only draws a pre-defined string onto
a PNG. Hopefully more functionality soon.

## Theory of Operation

This programme creates a RGBA image and superimposes various things upon it
using a combination of FreeType2 and Pixman then encodes the sequence with
gstreamer.

## TODO

* Replicate this project with simple ASS subtitles
