# The MT-32's timbres in General MIDI

## What it is

A map from the Roland MT-32's preset timbres to General MIDI's
programs, for games whose music was written for an MT-32: `fromMt32`,
in `src/audio/mt32_map.cpp`. Without it such music plays each part on
whatever General MIDI program has the MT-32 timbre's number, a piano
for strings, say. With it each plays on the General MIDI instrument
most like the timbre.

## What Reluva supports

- **`midi_map` = `mt32`** (the launcher's *Music Written For*, *Roland
  MT-32*), for every engine whose games have MIDI and whose instruments
  come from the *MIDI Synthesizer* choice: the `dos` engine's MPU-401,
  and the `windows` engine's midiOut and MCI sequencer. Unset or
  `general`, the music plays as sent.
- **Every synthesizer:** Reluva's own instruments, the OPL3's FM
  voices, a sound font or DLS file, Windows' gm.dls, and a MIDI output
  of this computer (for a General MIDI device on it; an MT-32 on it is
  left at *General MIDI*, as it plays its own timbres).
- **Program changes** on channels other than 10 go through the map; the
  rest of the messages are sent as they came.

Not done:

- **The rhythm part's keys:** the MT-32's rhythm part is on channel 10,
  as General MIDI's drums are, and its keys are played as sent. The
  Sound List read for this has no chart of the rhythm part's keys, so
  none is mapped.
- **Timbres a game makes itself:** a game that sends its own timbres to
  the MT-32 by system exclusive messages, and selects them by program
  change, plays the preset timbre of that number's map instead.
- **Its other settings** sent by system exclusive, such as each part's
  channel, reverb and the patches' key shifts, are ignored, as the
  synthesizer ignores other makers' messages.
- **Tried in a game:** only by the tests so far.

## How it works

`fromMt32` wraps the chosen instruments, which are played as before,
and gives the synthesizer the map (`MidiInstruments::programMap`). The
synthesizer changes a program change's program through it as the
message is sent, before it's kept, played or passed to a port.

That a program change's number selects the timbre with that number in
the Sound List, 0 for 001, is how the MT-32 is set when it starts
*(inferred)*; a game may set its patches otherwise by system exclusive
messages, which aren't followed.

The map, the MT-32's program number and its timbre's name by the Sound
List, and General MIDI's program counted from 1, as its list prints
them:

| MT-32 | Timbre | General MIDI |
|---|---|---|
| 001 | Acou Piano 1 | 1 |
| 002 | Acou Piano 2 | 2 |
| 003 | Acou Piano 3 | 1 |
| 004 | Elec Piano 1 | 5 |
| 005 | Elec Piano 2 | 6 |
| 006 | Elec Piano 3 | 5 |
| 007 | Elec Piano 4 | 6 |
| 008 | Honkytonk | 4 |
| 009 | Elec Org 1 | 17 |
| 010 | Elec Org 2 | 18 |
| 011 | Elec Org 3 | 19 |
| 012 | Elec Org 4 | 19 |
| 013 | Pipe Org 1 | 20 |
| 014 | Pipe Org 2 | 20 |
| 015 | Pipe Org 3 | 21 |
| 016 | Accordion | 22 |
| 017 | Harpsi 1 | 7 |
| 018 | Harpsi 2 | 7 |
| 019 | Harpsi 3 | 7 |
| 020 | Clavi 1 | 8 |
| 021 | Clavi 2 | 8 |
| 022 | Clavi 3 | 8 |
| 023 | Celesta 1 | 9 |
| 024 | Celesta 2 | 9 |
| 025 | Syn Brass 1 | 63 |
| 026 | Syn Brass 2 | 64 |
| 027 | Syn Brass 3 | 63 |
| 028 | Syn Brass 4 | 64 |
| 029 | Syn Bass 1 | 39 |
| 030 | Syn Bass 2 | 40 |
| 031 | Syn Bass 3 | 39 |
| 032 | Syn Bass 4 | 40 |
| 033 | Fantasy | 89 |
| 034 | Harmo Pan | 90 |
| 035 | Chorale | 92 |
| 036 | Glasses | 99 |
| 037 | Soundtrack | 98 |
| 038 | Atmosphere | 100 |
| 039 | Warm Bell | 89 |
| 040 | Funny Vox | 86 |
| 041 | Echo Bell | 103 |
| 042 | Ice Rain | 97 |
| 043 | Oboe 2001 | 69 |
| 044 | Echo Pan | 103 |
| 045 | Doctor Solo | 81 |
| 046 | Schooldaze | 101 |
| 047 | Bellsinger | 54 |
| 048 | Square Wave | 81 |
| 049 | Str Sect 1 | 49 |
| 050 | Str Sect 2 | 49 |
| 051 | Str Sect 3 | 50 |
| 052 | Pizzicato | 46 |
| 053 | Violin 1 | 41 |
| 054 | Violin 2 | 41 |
| 055 | Cello 1 | 43 |
| 056 | Cello 2 | 43 |
| 057 | Contrabass | 44 |
| 058 | Harp 1 | 47 |
| 059 | Harp 2 | 47 |
| 060 | Guitar 1 | 25 |
| 061 | Guitar 2 | 26 |
| 062 | Elec Gtr 1 | 27 |
| 063 | Elec Gtr 2 | 28 |
| 064 | Sitar | 105 |
| 065 | Acou Bass 1 | 33 |
| 066 | Acou Bass 2 | 33 |
| 067 | Elec Bass 1 | 34 |
| 068 | Elec Bass 2 | 35 |
| 069 | Slap Bass 1 | 37 |
| 070 | Slap Bass 2 | 38 |
| 071 | Fretless 1 | 36 |
| 072 | Fretless 2 | 36 |
| 073 | Flute 1 | 74 |
| 074 | Flute 2 | 74 |
| 075 | Piccolo 1 | 73 |
| 076 | Piccolo 2 | 73 |
| 077 | Recorder | 75 |
| 078 | Pan Pipes | 76 |
| 079 | Sax 1 | 66 |
| 080 | Sax 2 | 67 |
| 081 | Sax 3 | 68 |
| 082 | Sax 4 | 65 |
| 083 | Clarinet 1 | 72 |
| 084 | Clarinet 2 | 72 |
| 085 | Oboe | 69 |
| 086 | Engl Horn | 70 |
| 087 | Bassoon | 71 |
| 088 | Harmonica | 23 |
| 089 | Trumpet 1 | 57 |
| 090 | Trumpet 2 | 57 |
| 091 | Trombone 1 | 58 |
| 092 | Trombone 2 | 58 |
| 093 | Fr Horn 1 | 61 |
| 094 | Fr Horn 2 | 61 |
| 095 | Tuba | 59 |
| 096 | Brs Sect 1 | 62 |
| 097 | Brs Sect 2 | 62 |
| 098 | Vibe 1 | 12 |
| 099 | Vibe 2 | 12 |
| 100 | Syn Mallet | 13 |
| 101 | Windbell | 10 |
| 102 | Glock | 10 |
| 103 | Tube Bell | 15 |
| 104 | Xylophone | 14 |
| 105 | Marimba | 13 |
| 106 | Koto | 108 |
| 107 | Sho | 21 |
| 108 | Shakuhachi | 78 |
| 109 | Whistle 1 | 79 |
| 110 | Whistle 2 | 79 |
| 111 | Bottleblow | 77 |
| 112 | Breathpipe | 77 |
| 113 | Timpani | 48 |
| 114 | Melodic Tom | 118 |
| 115 | Deep Snare | 119 |
| 116 | Elec Perc 1 | 119 |
| 117 | Elec Perc 2 | 119 |
| 118 | Taiko | 117 |
| 119 | Taiko Rim | 117 |
| 120 | Cymbal | 120 |
| 121 | Castanets | 116 |
| 122 | Triangle | 113 |
| 123 | Orche Hit | 56 |
| 124 | Telephone | 125 |
| 125 | Bird Tweet | 124 |
| 126 | One Note Jam | 82 |
| 127 | Water Bells | 99 |
| 128 | Jungle Tune | 97 |

## Sources and checks

- **The timbres' numbers and names:** Roland's *MT-32 Sound List*, its
  *Preset Timbre Map* (two pages), read from a scan the project's
  maintainer supplied *(published)*.
- **Which General MIDI program each plays:** Reluva's own choice, by
  the timbre's name and its group in the Sound List (Piano, Organ,
  Strings, Effects and so on).
- **Confidence:** published, and Reluva's own for the instruments.
- `common.unit.midi_port`'s `mt32 map`: a melodic part's program
  change sent through the map, the rhythm part's channel and notes as
  they came; the map chosen by `midi_map` over each synthesizer,
  FM's among them, and not otherwise.
- `gui.unit.midi_choice` and `common.unit.midi_port`'s `rows`: the
  launcher's *Music Written For* row.

## Used by

- `src/audio/midi.cpp`: the synthesizer's program changes.
- `src/audio/midi_choice.cpp`: the `midi_map` setting.
- `src/gui/launcher_settings.cpp`: the launcher's row.
