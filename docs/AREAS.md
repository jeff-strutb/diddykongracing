# Who writes what

Each area has one writer, who alone writes its files. The lots are `build/lots/LOT.txt`.

| Area | Lots | Files under |
|---|---|---|
| music | music audiomgr soundplayer audiolines audioline3d vehiclesound01-02 | src/audio |
| synth | seqplayer seqcommands sndplayer reverb synth | src/audio |
| machine | boot joypad pakrumble romload sched video framecopy rcp screens stackcheck inflate crash print memory | src/system, src/drawing, src/saves |
| objectsA | objects01-05 | src/objects |
| objectsB | objects06-10 | src/objects |
| objectsC | objects11-13 lights models | src/objects |
| behaviourA | objbehaviour01-04 | src/objects/kinds |
| behaviourB | objbehaviour05-08 | src/objects/kinds |
| racerA | racer01-05 | src/racing |
| racerB | racer06-10 | src/racing |
| racerC | racer11-13 boss1-6 | src/racing |
| tracks | tracks01-04 | src/tracks |
| water | tracks05-06 waves01-04 | src/tracks |
| flow | camera01-02 level game01-02 | src/drawing, src/racing, src/system |
| saves | savedata01-02 textures01-02 | src/saves, src/drawing |
| menuA | menu01-05 | src/menus |
| menuB | menu06-10 | src/menus |
| menuC | menu11-16 | src/menus |
| raceui | raceui01-06 | src/menus |
| effects | weather01-02 particles01-03 | src/effects |
| text | transition textbox font | src/drawing, src/menus |
| hand | objshade collision animate mathutil inflateblock entry | asm, src/math, src/objects, src/tracks, src/system |
