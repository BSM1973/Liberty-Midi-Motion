#include "MidiFoundation.h"
int main()
{
    MidiFoundation m;
    if (m.inputEvents.load() != 0 || m.lastNote.load() != -1) return 1;
    m.observe(60, 100); m.forwarded();
    m.observe(-1, 0); m.forwarded();
    if (m.inputEvents.load() != 2 || m.outputEvents.load() != 2) return 2;
    if (m.lastNote.load() != 60 || m.lastVelocity.load() != 100) return 3;
    m.observe(127, 1); m.forwarded();
    if (m.lastNote.load() != 127 || m.lastVelocity.load() != 1) return 4;
    return 0;
}
