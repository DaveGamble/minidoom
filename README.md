This is a repo for a fork of DIYDoom [https://github.com/amroibrahim/DIYDoom/tree/master].

It's in a very rough state, and includes SDL2 directly. It may make your eyes bleed. Tidying is for later.

TODO:
Wishlist:
- View bob?
- Be really cool if we could do, like, doors and floor movements and stuff?
- SFX / Music
- A nice interface for selecting weapons and drawing firing animations?
- Lighting effects more like the original
- Optimising performance? Prerender textures?
- Remove std::list std::vector? Go full c89?


Build is for Xcode on Apple Silicon macs (but if you replaced the precompiled SDL binary you could do whatever)

Requires a WAD file next to the binary or crashy times. See DIYDoom.cpp

## Credits

- [DIYDoom](https://github.com/amroibrahim/DIYDoom) by Amro Ibrahim, which this is a fork of.
- The Unofficial Doom Specs v1.666 (1994) by Matt Fell, which the tables of line types, things and animated textures are based on. Thank you, Matt!
