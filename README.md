# Slagalica

**Slagalica** je VST3 sampler plugin (Windows) koji reže sample na komade (slice) i od njih slaže
nasumične patterne. Pattern se vidi u pluginovom piano rollu i jednim potezom mišem (drag & drop)
prebacuje u DAW kao MIDI.

![Slagalica](docs/screenshot.png)

## Kako radi

1. **Učitaj sample** – gumb `LOAD` ili povuci audio datoteku na plugin (WAV, AIFF, FLAC, MP3, OGG).
2. **Izreži ga** – odaberi `CHOP MODE`:
   - **Equal** – jednaki dijelovi (2, 4, 8, 16, 32, 64), broj biraš u `SLICES`.
   - **Transient** – plugin sam nađe udarce; `SENS` određuje osjetljivost.
   - **Lazy** – ručno: pokreni sample (`PLAY` ili tipka `P`) i u ritmu pritišći `TAP` (ili tipku `T`).
     Markeri se mogu i ručno uređivati u svakom modu: dvoklik = novi marker, povuci = pomakni,
     desni klik = obriši. `CLEAR` briše sve markere.
3. **RANDOMIZE** (ili tipka `R`) – plugin složi nasumični pattern od komada. Svaki novi klik daje novi pattern.
   - `BARS` – duljina patterna: 1, 2, 4, 8 ili 16 taktova (4/4)
   - `GRID` – kvantizacija: 1/4, 1/8, 1/16, 1/32, 1/8T, 1/16T
   - `DENSITY` – koliko koraka mreže dobije notu
   - `REPEAT` – šansa da nota ponovi prethodni slice
   - `PITCH %` i `RANGE` – šansa i raspon (± polutonova) promjene pitcha
   - `GATE` – duljina nota
   - `SWING` – pomiče svaki drugi korak mreže kasnije (100 % = triola), primjenjuje se na preview i MIDI izvoz
   - `HUMAN` – nasumična jačina (velocity) nota
   - `RATCHET` – šansa da nota postane brzi roll od 2–4 udarca
   - `REVERSE` – šansa da nota svira slice unatrag
   - `PROB` – koliki dio nota svira samo ponekad (30–80 % šanse svaki put kad loop dođe do njih), pa pattern živi
   - `OFFSET` – šansa da nota krene od nasumičnog mjesta unutar slicea
   - `STUTTER` – šansa za stutter: početak slicea se brzo ponavlja (1/32, 1/64 ili 1/128)
   - `SCALE` – promjene pitcha ostaju u ljestvici (Major, Minor, Dorian, Pentatonic, Blues…), u odnosu na ton samplea.
     Ctrl+kotačić u piano rollu tada skače po tonovima ljestvice.
   - `SAMPLE KEY` i `SONG KEY` – tonalitet samplea i tonalitet pjesme. Kad se razlikuju, cijeli sample se transponira
     u tonalitet pjesme najkraćim putem (najviše ±6 polutonova, npr. C → A = -3), a `SCALE` tada vrijedi za SONG KEY.
     `AUTO` prepozna tonalitet samplea iz zvuka (kromagram + Krumhansl-Schmuckler profili dura i mola) i postavi
     SAMPLE KEY; ako je SCALE bio Chromatic, postavi ga na Major ili Minor. Za bubnjeve to nema smisla, za melodije da.
   - `POLY` – polimetrija: figura od 3, 5, 7… koraka ponavlja se preko taktova (ljubičaste isprekidane crte u piano rollu)
   - **Knobovi rade uživo:** svi knobovi u PATTERN panelu (osim BARS, GRID i POLY) mijenjaju **postojeći** pattern
     dok svira, bez novog RANDOMIZE. Svaka nota pri nastanku dobije svoje fiksne "kockice", pa npr. `STUTTER`
     samo doda ili makne stutter na istim notama, a `DENSITY` dodaje ili skriva note. Kad knob vratiš, dobiješ točno
     stari pattern. Ručno postavljene stvari (izbornik note, Ctrl+kotačić, pomicanje u drugi red) i zaključani
     koraci ostaju. Promjena ide u povijest kad pustiš knob, a undo / memorija vraćaju i položaj knobova.
4. **VARIATION** (ili tipka `V`) – mijenja samo dio postojećeg patterna; koliki dio određuje `AMOUNT`.
   - **Zaključavanje:** klik na traku s brojevima taktova iznad piano rolla (ili Ctrl+klik u mreži)
     zaključava korak. Zaključani korak zadržava notu ili pauzu kod RANDOMIZE i VARIATION. `UNLOCK` otključava sve.
   - **Povijest:** `<` i `>` (ili Ctrl+Z / Ctrl+Y) vraćaju prethodne patterne – pamti se zadnjih 50.
   - **MEMORY A–H:** klik na prazno mjesto spremi trenutni pattern, klik na puno mjesto ga učita.
     Shift+klik prepisuje, desni klik otvara izbornik. Memorija se sprema u projekt.
5. **PREVIEW** (ili `Space`) – preslušaj pattern. Kad DAW svira, preview prati tempo i poziciju DAW-a.
   **SYNC** (uključen): Play u DAW-u sam pokrene preview, Stop ga zaustavi. Ako na traci već svira povučeni MIDI clip,
   plugin to prepozna po notama iz DAW-a i ugasi svoj preview, da se pattern ne čuje dvaput. Isključi SYNC ako
   želiš ručno upravljati previewom.
6. **DRAG MIDI** – povuci taj okvir na MIDI/instrument traku u DAW-u. `SAVE MIDI` sprema `.mid` datoteku.
   **DRAG WAV** – povuci gotov zvuk (renderirani loop, bez prekida na kraju) na audio traku. Desni klik = spremi `.wav`.
7. **SONG** – upiši redoslijed memorija (npr. `AABA` ili `ABACABAD`, do 32 slova) i uključi `SONG`:
   PREVIEW, DRAG MIDI i DRAG WAV tada koriste cijelu pjesmu. Pored polja se vidi koji dio trenutno svira (npr. `B 2/4`).

Pattern se može i ručno urediti u piano rollu:
- klik na prazno polje doda notu (povuci udesno da bude dulja), klik na notu je obriše, povlačenje je pomiče
- rubovi note (dvosmjerna strelica) produžuju ili skraćuju notu
- kotačić miša = horizontalni zoom, Shift+kotačić = vertikalni zoom, desni klik na traku taktova = reset zooma
- Ctrl+kotačić iznad note mijenja pitch
- desni klik na notu: Reverse, Probability, Start offset, Stutter, pitch na 0, brisanje.
  Na noti se vidi: žuta strelica ◄ = reverse, `60%` = probability, žuta crtica = offset, crtice pri dnu = stutter

`CLEAR` isprazni piano roll: u Equal modu ostaje odabrani broj redova (sliceova), a Lazy i Transient
se vraćaju na 8 jednakih dijelova (8 praznih redova). Ctrl+Z vraća obrisani pattern.

## Time stretch

Red `TIME STRETCH` ispod waveforma rasteže ili sabija **cijeli sample** tako da traje točno
1, 2, 4, 8 ili 16 taktova u tempu DAW-a (`Auto` sam odabere najbliži broj taktova).
Kad promijeniš tempo u DAW-u, sample se automatski ponovno prilagodi. Sliceovi i markeri prate audio,
a original ostaje sačuvan: `Off` vraća originalni sample.

| Mod | Za što | Algoritam |
|---|---|---|
| **Beats (drums)** | bubnjevi, loopovi, perkusije | sample se reže na transijentima; prvih 25 ms svakog udarca kopira se netaknuto (attack ostaje oštar), rasteže se samo rep udarca (WSOLA), a svaki udarac pada točno na novo mjesto u ritmu |
| **Tonal (melodic)** | melodije, akordi, vokali, padovi | fazni vokoder [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) (MIT) – visina tona ostaje ista, bez "metalnog" zvuka |
| **Re-Pitch** | vinil / sampler efekt | promjena brzine – mijenja se i tempo i visina tona (kvalitetno resamplanje) |

Info traka prikazuje originalni tempo sample-a, tempo DAW-a i omjer (npr. `1 BAR // 100.0 BPM -> 120.0 BPM // x0.83`).
Najbolje zvuči između x0.75 i x1.5; izvan toga info postaje ružičast – probaj drugi broj taktova.
Obrada ide u pozadini (`PROCESSING...`), pa plugin ne zastajkuje.

## Postavke slicea

Desni klik na slice u waveformu → **Postavke slicea**: `GAIN`, `PITCH`, `REVERSE` i envelope `ATTACK / DECAY / SUSTAIN / RELEASE`
samo za taj slice (ATTACK i RELEASE prate globalne knobove dok ih ne promijeniš). Slice s vlastitim postavkama
dobije oznaku pri dnu waveforma (npr. `REV -5 ENV`). `RESET` vraća zadano.

## MIDI mapiranje

- Slice 1 svira na noti `ROOT` (zadano **C1**, MIDI nota 36), slice 2 na C#1 i tako dalje kromatski prema gore.
- Promjena pitcha zapisuje se kao **pitch bend** prije svake note. `BEND` (zadano ±24 polutona) mora
  biti isti kao kad je pattern napravljen.
- `THRU` (playthrough, uključeno) – duga nota svira dalje preko markera u sljedeće slice-ove; isključeno = slice staje na svom markeru.
- `1-SHOT` – duljina note se ignorira: zvuk svira do kraja slicea (s `THRU` do kraja samplea). Isključeno = zvuk traje koliko i nota.
- `MONO` – svaka nova nota odmah prekida prethodnu (jedan glas, klasično za breakove). Razlika se čuje samo kad se zvukovi
  preklapaju, npr. s `1-SHOT` + `THRU` ili dugim `RELEASE`.
- Reverse, probability, offset i stutter note izvoze se kao MIDI kontroleri prije svake note:
  **CC102** reverse (127 = da), **CC103** probability (0–127), **CC104** start offset, **CC105** stutter (0–3).
  Slagalica ih čita iz DAW-a, pa MIDI clip svira isto kao preview (probability se baca svaki put iznova).
- Sample (do 2 minute) sprema se unutar projekta, pa se projekt otvara i kad se originalna datoteka premjesti.

## Instalacija (Windows)

1. Otvori karticu **Actions** na GitHubu, otvori zadnji uspješan build i preuzmi `Slagalica-VST3-Windows`.
   Kad se napravi tag `v...` (npr. `v0.1.0`), gotov zip se pojavi i pod **Releases**.
2. Raspakiraj i kopiraj mapu `Slagalica.vst3` u `C:\Program Files\Common Files\VST3\`.
3. U DAW-u ponovno skeniraj pluginove i dodaj **Slagalica** kao instrument.

## Build iz izvornog koda

Potrebno: CMake 3.24+ i Visual Studio 2022 (C++). JUCE 8.0.9 i Signalsmith Stretch se preuzimaju automatski.

```bash
cmake -B build
cmake --build build --config Release --target Slagalica_VST3
```

Plugin se nalazi u `build/Slagalica_artefacts/Release/VST3/Slagalica.vst3`.
Testovi: `cmake -B build -DSLAGALICA_BUILD_TESTS=ON`, zatim build i pokretanje `SlagalicaTests`.

## Struktura

| Datoteka | Sadržaj |
|---|---|
| `Source/PluginProcessor.*` | parametri, rezanje, randomize, preview, spremanje stanja |
| `Source/Slicer.*` | rezanje na jednake dijelove i detekcija transijenata |
| `Source/TimeStretch.*` | time stretch: Beats (transijenti + WSOLA), Tonal (Signalsmith), Re-Pitch |
| `Source/Pattern.*` | generator patterna i MIDI izvoz |
| `Source/SamplerEngine.*` | reprodukcija sliceova (envelope, pitch, polifonija) |
| `Source/UI/*` | waveform, piano roll, postavke slicea, drag MIDI / WAV, izgled |

Efekti (filter, chorus, delay, reverb…) dolaze u sljedećoj fazi.
