# dr_mp3

`dr_mp3.h` is [mackron/dr_libs](https://github.com/mackron/dr_libs)' MP3 decoder, at commit
`dfbebc36e7a17a0f9511798c1bd77d96f0e74413` (version 0.7.5), unchanged. It is available as public domain
(Unlicense) or under the MIT No Attribution license; see the end of the header.

`dr_mp3.c` compiles its implementation (`zig build`, without the game's flags). The sound mixer
(`src/sdl3/sdl3_sound.c`) decodes the game's MP3 music and ambient tracks and the sample banks' MP3 entries with it.
