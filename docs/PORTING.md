# AmiWargus – stan portu (Stratagus + Wargus na Amigę 68k)

Zasady ogólne: `../PORTING_PLAN.md`. Zasady projektu: `CLAUDE.md`. Ten plik: stan prac, decyzje, liczby.

## Stan prac

| Krok | Stan |
|---|---|
| F0.1 Klon upstreamu, zapisane commity | ✅ 26.11.2026 |
| F0.2 Zależności i standard C++ – spis | ✅ spis; decyzje ⏳ (użytkownik) |
| F0.3 Ślady portów amigowych / big endian w upstreamie | ✅ sprawdzone: brak |
| F0.4 Wzorzec na PC (MSYS2 UCRT64), dane z `wartool`, kampania i potyczka | ⏳ zbudowany, dane wyciągnięte, menu i potyczka startują (log); kampania i ocena obrazu/dźwięku przez użytkownika – do zrobienia |
| F0.5 Najcięższa powtarzalna scena, podział czasu na PC | ✅ 8 AI 30 min: poziom 1 (~200 jednostek, powtarzalna) i poziom 5 (~500 jednostek) |
| F0.6 Szacunek kosztu na 68060 | ✅ zgrubny (stosunek 35–70× z Syndicate Wars); pomiar dopiero w F3 |
| F0.7 Decyzje i akceptacja użytkownika (wyjście z fazy 0) | ✅ 26.11.2026 (sposób, kompilator, backend, punkt startu); otwarte: prośba o źródła OS4, zakres 1. wersji |
| F3.1 Narzędzia: Docker z gcc dla m68k-amigaos, próbna kompilacja C++17 | ✅ 26.11.2026: 227/251 plików przechodzi kontrolę składni bez zmian; `std::filesystem` zawiesza Amigę 2 |
| F3.2 Skrypt budowy Amigi, pierwsze linkowanie | ✅ 26.11.2026: `build/amiga/stratagus` 5,85 MB, sterowniki SDL „dummy”; jeszcze nieuruchomiony |
| F3.3 Pierwsze uruchomienie: WinUAE | ✅ 26.11.2026: scena 8 AI gra 900 cykli, `SyncHash` w cyklu 900 = PC (`5610f896`) |
| F3.3b Pomiar logiki na Amidze 2 (ta sama scena, sterowniki `dummy`) | ✅ 26.11.2026: `SyncHash` = PC; z szybkim przydziałem pamięci 9–59 ms na cykl (budżet 33,3) |
| F4.0 Pierwsze optymalizacje logiki (z pomiaru): szybki `malloc`, łatka 0004 AI | ✅ 26.11.2026: scena kontrolna 73 → 6 ms na cykl (Amiga 1) |
| F3.4a Sterownik obrazu RTG (Picasso96) + mysz i klawiatura | ⏳ pierwszy obraz w WinUAE 26.11.2026 (`docs/first-picture-winuae-2026-11-26.png`); prawdziwa Amiga, sterowanie i pomiar klatki do zrobienia |
| F3.4b Sterownik dźwięku (bez wątków SDL) | ⏳ |

## Źródła (punkt startu)

| Repo | Commit | Data | Opis |
|---|---|---|---|
| `github.com/Wargus/stratagus` → `upstream/stratagus` | `f9e030b2c7d22c5b5289d957d4e8ffb55dff5135` | 23.11.2026 | `master`, `v3.3.2` + 1127 commitów |
| `github.com/Wargus/wargus` → `upstream/wargus` | `24672aed09c5732f555fad4d52f24ce6f050ae32` | 16.11.2026 | `master`, `v3.3.2` + 155 commitów |

Najnowszy tag w obu repo to `v3.3.2`; tagu `v3.3.3` (wersja portu OS4 Steffena Häusera) nie ma.
Do decyzji: start z `v3.3.2` (stabilny) czy z `master`. Submoduł `third-party`
(`github.com/Wargus/dependencies`) nie jest pobrany.

## Co wynika z kodu upstreamu (26.11.2026)

- **Rozmiar:** silnik ok. 121 tys. linii C++ (`src/`), największe: `ui` 13,9 tys., `unit` 13,5 tys.,
  `stratagus` 10,6 tys., `action` 9,2 tys., `map` 8,9 tys., `network` 8,7 tys., `video` 7,0 tys.
- **Standard: C++17** (`CMAKE_CXX_STANDARD 17`, tak samo w `v3.3.2` i w Wargusie), CMake ≥ 3.25.
  Użycie w plikach `src/`: `std::string_view` 176, `std::optional`/`variant` 46, `std::filesystem` 33,
  `<charconv>` 2, `<regex>` 1, wątki 1, OpenMP 3 (opcja `WITH_OPENMP`).
  Wniosek: bebbo gcc 6.5 (C++11/14) nie wystarczy. Kandydat: obraz Diablo
  `amigadev/crosstools:m68k-amigaos-gcc10` (nowy gcc, C++23). Do sprawdzenia: `std::filesystem`
  i `<charconv>` w libstdc++ dla m68k-amigaos (w Diablo – jak rozwiązane).
- **Tempo logiki: 30 cykli/s** (`CYCLES_PER_SECOND = 30`, `src/include/settings.h:69`) przy prędkości normalnej.
- **Zależności wymagane:** SDL2, SDL2_mixer, SDL2_image, Lua 5.1 (dokładnie), tolua++, libpng, zlib.
  **Opcjonalne:** BZip2, Ogg/Vorbis, Theora, StackTrace, OpenMP.
- **Obraz:** klatka składana w powierzchni **32-bitowej** (`TheScreen`, `video.cpp:283`), wysyłana
  teksturą ARGB8888 przez `SDL_Renderer` (`video.cpp:300`). Grafiki jednostek są 8-bitowe z paletą
  (`graphic.cpp:879`), kursory i przezroczystości 32-bitowe. Ryzyko z `CLAUDE.md` potwierdzone:
  bez zmiany drogi obrazu każda klatka 640×480 to 1,2 MB w 32 bitach.
- **SDL w kodzie:** 47 plików; głównie `SDL_Surface` (102 użycia), `SDL_Rect`, `SDL_BlitSurface`,
  `SDL_CreateRGBSurface`, zdarzenia, `SDL_GetTicks`, `SDL_RWops`; shadery OpenGL (`SDL_GL_GetProcAddress`, 30) do wyłączenia.
- **Ślady Amigi:** żadnych (`__amigaos4__`, `__MORPHOS__`, `__AROS__`, `AMIGA` – 0 trafień).
  **Big endian:** tylko 4 miejsca w 3 plikach (`fow.h`, `script_tileset.cpp`, `movie.cpp`) – kod
  w praktyce nie jest przygotowany na big endian. Poprawek z portu OS4 w upstreamie nie ma.
- **Arytmetyka:** `double`/`float` w 52 plikach, typy 64-bitowe w 7 – do przejrzenia pod kątem 060
  (FPU jest na 060 pełnym; 64-bit MULS/DIVS – `-mtune=68060`, `find64.sh`).

## Wzorzec na PC (26.11.2026)

- **Budowa:** `tools/build_pc_ref.sh` (MSYS2 UCRT64, gcc 16.2, Ninja) → `build/pc-ref/stratagus/stratagus.exe`
  (Stratagus **3.3.3**, `master` f9e030b2c – ten sam numer co port OS4) i `build/pc-ref/wargus/wartool.exe`.
  Skrypt jest złożony z kroków wykonanych ręcznie; w całości jeszcze nie był uruchomiony.
  Zależności z submodułu `third-party` (Lua 5.1.5 + tolua++, SDL2, SDL2_image, SDL2_mixer, zlib, png, ogg, vorbis);
  bez Theory, OpenMP, StackTrace. Kod upstreamu bez zmian.
- **Przeszkody przy budowie** (obejścia w skrypcie): Ninja nie ma reguł dla bibliotek projektów zewnętrznych
  (budować cele po kolei); wyścig o `lua.h` (drugi przebieg); SDL2_image bierze WebP/AVIF/TIFF z MSYS2, a Stratagus
  ich nie linkuje (wyłączone); Wargus wymaga `-DWITH_STORMLIB=OFF` i bibliotek `shlwapi ole32 comdlg32 shell32`.
- **Dane użytkownika:** `warcraft2/war2/DATA` (paczka DOSBox, pliki z 2.12.1995). `wartool` rozpoznaje
  „UK/Australian original DOS CD”, **bez dodatku** (Beyond the Dark Portal). Braki paczki:
  - `SNDDAT.WAR` jest kopią `STRDAT.WAR` (bajt w bajt) – nie ma mowy do odpraw kampanii (88 wpisów);
  - nie ma `MUDDAT.CUD` (filmy) ani ścieżek CD-Audio (muzyka tylko jako MIDI z `MAINDAT.WAR`, 18 plików).
  `wartool` na obu brakach zawisa (błąd → okno komunikatu, proces czeka bez końca). Obejście:
  `tools/make_empty_war.py` robi w kopii danych (`build/pc-ref/src-data`) poprawne, puste archiwa
  (`SNDDAT.WAR` typ 2000, `MUDDAT.CUD` typ 6000). Mowa w odprawach wychodzi wtedy jako puste pliki.
- **Wyciąganie:** `wartool build/pc-ref/src-data build/pc-ref/data` z plikiem `portable-install` w katalogu
  docelowym (bez niego `wartool` kończy się wyjątkiem `filesystem error: Illegal byte sequence` przy katalogu
  dokumentów Windows). Potem dokopiować bez nadpisywania z `upstream/wargus`: `campaigns`, `maps`, `shaders`,
  `scripts` oraz `contrib` → `graphics/ui`. Wynik: **44 MB** (390 PNG, 446 `.gz`, 18 MIDI).
  W `scripts/wc2-config.lua` `wartool` wpisał `music_extension = ".wav"`, a muzyka jest w `.mid` – poprawione ręcznie.
- **Uruchomienie:** `stratagus.exe -d ../data -u ../user -W 640x480 -r [maps/skirmish/<mapa>.smp.gz]`
  (w `PATH` `C:/msys64/ucrt64/bin`). Sprawdzone z logu: start do menu (25 s bez błędu poza brakiem muzyki
  `.wav`), start potyczki `(2)2-players` z AI `wc2-air-attack` (30 s). Obrazu nie oglądałem – ocena użytkownika.

## Scena pomiarowa i podział czasu na PC (26.11.2026)

- **Łatka `patches/0001-amibench-game-loop-timing.patch`** (`src/include/amibench.h`, `mainloop.cpp`,
  `pathfinder.cpp`): wyłączona, dopóki nie ma zmiennej `AMIW_BENCH=<ostatni cykl>`. Mierzy czas sekcji pętli gry,
  co `AMIW_BENCH_STEP` cykli pisze linię do `AMIW_BENCH_OUT` (cykl, liczba jednostek, `SyncHash`, µs na cykl
  dla każdej sekcji / liczba wywołań) i kończy grę na zadanym cyklu. `AMIW_BENCH_FF=<cykl>`: do tego cyklu bez
  rysowania i bez czekania na klatkę. W trybie pomiaru gra nie pauzuje się po utracie fokusu okna.
  Narzędzie PC (licznik SDL, sumy 64-bit) – na Amigę trzeba je przepisać na `ReadEClock`.
- **Scena:** `tools/bench_pc.sh` – upstreamowy tryb „maszyna kontra maszyna”
  (`-b -c scripts/singleplayer.lua -G map=maps/skirmish/(8)garden-of-war.smp.gz,type=1,aiplayers=8`),
  mapa 128×128, 8 graczy AI, poziom trudności łatwy (tak ustawia skrypt), 54 000 cykli = 30 minut gry.
- **Powtarzalność:** dwa przebiegi dały identyczne `SyncHash` i liczby jednostek w 31 punktach (co 1800 cykli);
  przebieg z rysowaniem i bez rysowania ma te same sumy. Na big endian jeszcze niesprawdzone.
- **Pułapki:** sterownik SDL `dummy` blokuje pętlę gry (nie używać); bez okna z fokusem gra stoi w pauzie
  (`PauseOnLeave`), stąd wymuszenie w łatce; `-g` nie było przyczyną. Okno gry pojawia się na pulpicie.
- **Wyniki** (ten PC, gcc 16.2 `-O3`; pełny zapis `docs/bench-pc-8ai-2026-11-26.txt`), µs na cykl gry:

  | Okres gry | Jednostek | Jednostki (`UnitActions`) | AI (`PlayersEachSecond`) | Triggery (Lua) | Rysowanie | Uwagi |
  |---|---|---|---|---|---|---|
  | 0–2 min, z rysowaniem | 58–87 | 37–76 | 28–37 | 33 | 1,9 ms na klatkę | 1,58 klatki na cykl |
  | 8–12 min, bez rysowania | 147–180 | 30–33 | **448–2032** | 10–12 | – | szczyt AI |
  | 24–28 min, bez rysowania | 175–198 | 49–79 | 142–530 | 12–14 | – | bitwy, drugi szczyt AI |
  | 28–30 min, z rysowaniem | 184 | 162–170 | 46–59 | 45 | 1,9–2,3 ms na klatkę | prezentacja 14 ms/klatkę = karta PC, bez znaczenia |

  Szukanie drogi (`NewPath`, liczone wewnątrz powyższych): 1–12 µs na cykl, do 12 600 wywołań na minutę gry.
  Minimapa 3 µs, mgła wojny 59 µs na cykl przy rysowaniu, pociski < 3 µs.
- **Wnioski (PC, nie Amiga):**
  1. **AI ma szczyty:** średnio 2 ms na cykl przez całe minuty gry, czyli ok. **3,8 ms na jedno wywołanie**
     `PlayersEachSecond` (960 wywołań na minutę). To o rząd wielkości więcej niż cała reszta logiki –
     pierwszy kandydat do profilowania (co dokładnie liczy: Lua, szukanie miejsca na budynek, drogi).
  2. Logika jednostek rośnie z rysowaniem (37 → 162 µs przy tej samej liczbie jednostek co bez rysowania 50) –
     prawdopodobnie animacje / pamięć podręczna; do sprawdzenia.
  3. **Rysowanie klatki 640×480 w 32 bitach: ok. 2 ms na PC** – największa stała pozycja; na Amidze przy 30 cyklach/s
     budżet cyklu to 33,3 ms na wszystko.
  4. Scena jest lekka: AI na poziomie łatwym dochodzi tylko do ~200 jednostek razem. Do fazy 4 potrzebna cięższa
     scena (wyższy poziom AI albo przełącznik stawiający armie, jak `ZOD_BENCHARMY`).
- **Szacunek dla 68060 (zgrubny, nie pomiar):** jedyny zmierzony stosunek PC → 68060 w naszych portach to
  **35–70×** dla kodu C w Syndicate Wars (`Syndicate Wars/docs/amiga/arm-plan.md`, Amiga 2, Warp 7060). To C, nie C++,
  i mocno zależy od wzorca dostępu do pamięci (chybienie do DDR3 600–800 ns, L2 96 KB). Przeliczenie wyników PC:

  | Pozycja | PC | 68060 przy 35–70× | Budżet 33,3 ms na cykl |
  |---|---|---|---|
  | Logika w końcówce (jednostki + AI + triggery) | 0,27 ms na cykl | 9–19 ms na cykl | mieści się, zostaje 14–24 ms |
  | AI w szczytach, średnio | 2 ms na cykl | 70–140 ms na cykl | 2–4 razy za dużo, przez minuty gry |
  | AI, jedno wywołanie w szczycie | 3,8 ms | 130–270 ms | przycięcie co sekundę na każdego gracza AI |
  | Rysowanie klatki drogą upstreamu (32 bity) | 2 ms na klatkę | 70–140 ms na klatkę | 7–14 kl./s – droga obrazu do wymiany |

  Wniosek: przy ~200 jednostkach zwykła logika powinna się zmieścić, ale szczyty AI i rysowanie całej klatki
  w 32 bitach nie. Prawdziwa liczba: pierwszy build Amigi (F3), ta sama scena, ten sam `SyncHash`.

### Cięższa scena: 8 AI, poziom trudności 5 (26.11.2026)

`sh tools/bench_pc.sh <plik> 54000 50400 5` (skrypt robi `scripts/amibench.lua` = upstreamowy `singleplayer.lua`
z podmienionym poziomem trudności). Zapis: `docs/bench-pc-8ai-d5-2026-11-26.txt`. Jeden przebieg (powtarzalność
tej odmiany jeszcze niesprawdzona drugim przebiegiem).

| Okres gry | Jednostek | Jednostki | AI | Triggery | Szukanie drogi (w tym) | Rysowanie |
|---|---|---|---|---|---|---|
| 2–4 min, bez rysowania | 186–286 | 68–89 µs | **373–611 µs** | 8 µs | 7–12 µs | – |
| 10–28 min, bez rysowania | 388–508 | 98–243 µs | 110–167 µs | 9–13 µs | 14–38 µs | – |
| 28–30 min, z rysowaniem | 509–515 | **452–523 µs** | 214–303 µs | 59–71 µs | 48–52 µs | 2,9–3,6 ms na klatkę |

Przeliczenie zgrubne na 68060 (35–70×, nie pomiar): logika w końcówce 0,72–0,90 ms na cykl na PC →
**25–63 ms na cykl** przy budżecie 33,3 ms; rysowanie drogą upstreamu 100–250 ms na klatkę. Wniosek: przy ~500
jednostkach sama logika jest na granicy albo ponad budżetem, więc optymalizacja logiki jednostek i AI będzie potrzebna,
nie tylko nowa droga obrazu. To jest scena do fazy 4.

## Próby kompilatora dla Amigi (26.11.2026)

Obraz `amigadev/crosstools:m68k-amigaos-gcc10` (jest lokalnie): **gcc 16.2.1b (AmigaDev)**, CMake 4.4.5.
Flagi jak w Diablo: `-m68040 -mtune=68060 -mhard-float -mcrt=nix20 -fno-threadsafe-statics`.

- **Biblioteka C++17:** `string_view`, `optional`, `variant`, `from_chars` (całkowite), `map`, `unique_ptr` –
  kompilują się i **działają na Amidze 2** (program próbny wypisał poprawny wynik).
- **`std::filesystem`:** kompiluje się i linkuje, ale program próbny (`fs::path("PROGDIR:data") / "scripts"`,
  `fs::exists`) **zawiesił Amigę 2** (potrzebny reset). Potwierdza to zalecenie z Diablo: nie używać
  `std::filesystem` na Amidze, tylko własna cienka warstwa.
- **Wątki:** nie ma `std::mutex` / `std::thread` (jak w Diablo – atrapa). `<regex>` niesprawdzony osobno.
- **Kontrola składni całego silnika** (`tools/probe_syntax_amiga.sh`, 251 plików z budowy PC, nagłówki SDL2 /
  Lua / guisan z `third-party`, bez żadnych zmian w kodzie): **227 plików przechodzi, 24 nie**:
  - 13 × Theora (wyłączona), 1 × `win32/` (nie dla Amigi);
  - 6 × sieć (`ifaddrs.h`, `mdns.h`) – `net_lowlevel`, `net_message`, `mdns_wrapper`, `netsockets`, `netconnect`,
    `network`, a przez nagłówek także `ai/script_ai.cpp`;
  - `stratagus/util.cpp`: `uint32_t SyncRandSeed` kontra deklaracja (na m68k `uint32_t` to `unsigned long`);
  - `video/graphic.cpp`: 4 × `unsigned int*` → `Uint32*` (ta sama przyczyna);
  - `video/sdl.cpp`: brak `PIXMAPS`, lista `std::filesystem::path`.
  Czyli poza siecią do poprawienia są 3 pliki silnika. To tylko składnia: linkowanie, brakujące funkcje SDL
  i big endian wyjdą dopiero w budowie.

- **Kompilacja do plików obiektowych** (`tools/probe_objects_amiga.sh`, `-O2`, te same 227 plików): wszystkie
  się kompilują. Rozmiar razem: kod 3,0 MB, dane 108 KB, BSS 646 KB (bez Lua, zlib, png i 24 plików z listy wyżej).
  **64-bitowych `MULS.L`/`DIVS.L`: 0** (z `-mtune=68060`).
  Symbole, których nie definiuje żaden plik: 540 (`docs/amiga-undefined-symbols-2026-11-26.txt`), w tym to, co musi
  dać warstwa Amigi: **59 funkcji `SDL_`, 29 `Mix_`, 7 `IMG_`** (powierzchnie, blit, kursor, tekstura / renderer,
  `SDL_GetTicks`, RWops; lista wzrośnie o okno i zdarzenia z `video/sdl.cpp`, który jeszcze się nie kompiluje),
  55 `lua`, 31 `tolua`, 7 `gz` (biblioteki do zbudowania), reszta to biblioteka C++ i libc.
- Uwaga do skryptów: w tym obrazie Dockera nie montować niczego w `/tools` – kompilator przestaje być widoczny.

## Budowa dla Amigi (26.11.2026)

`sh tools/build_amiga.sh [clean]` → `build/amiga/stratagus` (bez symboli), `stratagus.debug`, `build.log`, `stratagus.map`.
Drzewo budowy w wolumenie Dockera `amiwargus-build`; źródła = `git HEAD` upstreamu + wszystkie `patches/*.patch`
(zmiany w drzewie roboczym `upstream/stratagus` nie wchodzą, dopóki nie trafią do łatki). Potrzebny wcześniej wzorzec PC
(`tolua.cpp`, `version-generated.h` z `build/pc-ref/stratagus`).

- **`port/amiga/CMakeLists.txt`** buduje wszystko ze źródeł dołączonych do Stratagusa (`third-party`):
  SDL 2.32.10, SDL_image (PNG z paletą przez stb_image), SDL_mixer (WAV, Ogg przez stb_vorbis, bez MIDI),
  Lua 5.1.5 + tolua++, zlib, guisan i silnik. Flagi: `-O2 -m68040 -mtune=68060 -mhard-float -mcrt=nix20
  -fno-threadsafe-statics`.
- **Warstwa SDL (decyzja robocza Claude, w ramach „natywny backend z podzbiorem SDL2”):** zamiast pisać własne
  powierzchnie i blity jak w Diablo, port używa **oryginalnego kodu SDL2** dla powierzchni, blitów, palet, zdarzeń,
  RWops i renderera programowego, a własne są tylko sterowniki: konfiguracja `port/amiga/sdl/SDL_config.h`,
  zegar `amiga_timer.c` (`ReadEClock`), a w F3.4 obraz RTG, zdarzenia Intuition i dźwięk. Powód: Stratagus używa
  59 funkcji `SDL_` z pełną semantyką (8 i 32 bity, klucz koloru, alfa), a kod SDL jest sprawdzony. Na razie sterowniki
  obrazu i dźwięku to `dummy` z SDL. Szybka droga obrazu (zmiany do VRAM) zastąpi później `SDL_Renderer`.
- **Zmiany w kodzie upstreamu:** tylko `patches/0002-amiga-types.patch` (`Uint32` w `graphic.cpp`, typ `SyncRandSeed`
  w `util.cpp`; na m68k `uint32_t` to `unsigned long`). Reszta poza upstreamem: `port/amiga/compat/ifaddrs.h` (atrapa),
  `compat/mdns.h` + `src/mdns_amiga.cpp` (wykrywanie gier LAN wyłączone – mDNS wymaga IPv6), `src/amiga_start.c`
  (stos 1 MB z `__stkinit`, `$VER`, `memalign`), definicje `PIXMAPS` i `INADDR_LOOPBACK`.
- **Wynik:** 0 nieudanych kroków, program 5,85 MB (z symbolami 6,57 MB): kod 5,24 MB, dane 57 KB, BSS 1,33 MB.
  Sprawdzenie binarki: `___stkinit` jest (stos z ikony będzie powiększany), 64-bitowych `MULS.L`/`DIVS.L` **0**.
- **Znane ryzyka przed pierwszym uruchomieniem:** `std::filesystem` (zawiesił Amigę 2 w programie próbnym), kod
  nieprzygotowany na big endian, `libsocket` z libnix otwiera `bsdsocket.library` (do sprawdzenia start bez stosu TCP).
- Konfiguracja WinUAE: `C:miga-dev\winuae\AmiWargus_A1200_OS32_net.uae` (`tools/make_winuae_cfg.py`), woluminy
  `AMIW:` = `build/amiga`, `AMIWDATA:` = `build/pc-ref/data`. Program próbny `tools/amiga/fsprobe.cpp`
  (`build/amiga/fsprobe`) sprawdza operacje `std::filesystem` krok po kroku – jeszcze nieuruchomiony.

## Pierwsze uruchomienie w WinUAE (26.11.2026)

Uruchamianie: `Execute AMIW:run-bench AMIW: AMIWDATA: <ostatni cykl> <krok> <cykl z rysowaniem> scripts/singleplayer.lua`
(`tools/amiga/run-bench`); wyniki w `RAM:amibench.txt`, `RAM:amiw-out.txt`, a w budowie ze śladem
(`sh tools/build_amiga.sh -DAMIW_TRACE=ON`) także `RAM:amiw-trace.txt` i `RAM:amiw-err.txt` (stderr).
Restart zawieszonego emulatora: `tools/winuae_restart.ps1`. `tools/trace_run.sh` pokazuje, gdzie kończy się ślad.

**Wynik:** silnik wczytuje skrypty Wargusa i mapę z `AMIWDATA:`, gra 900 cykli sceny 8 AI i kończy się czysto.
`SyncHash` w cyklu 900 = **`5610f896`, tak samo jak na PC** (cykle 300 i 600 nie mają odpowiednika w zapisie PC).
Czyli logika gry jest zgodna z PC także na big endian. Zapis: `docs/bench-winuae-first-run-2026-11-26.txt` –
czasy z emulatora nie są pomiarem.

**Błędy znalezione po drodze (wszystkie w kompilatorze / bibliotekach, nie w grze):**

1. **libstdc++ tego kompilatora nie pasuje do libnix w dwóch symbolach** (`tools/check_stdcxx_libc.sh`):
   - `___errno`: libstdc++ woła go jak funkcję `int *__errno(void)`, w libnix to zmienna → skok w dane przy
     każdym odczycie `errno` w bibliotece. To był powód zawieszenia Amigi 2 przez `fs::exists()` brakującego pliku
     (nie dwukropek w ścieżce).
   - `__ctype_`: libstdc++ bierze jego adres jako tablicę klas znaków, w libnix to wskaźnik na tablicę →
     `strumień >> słowo` dzielił tekst w losowych miejscach (błąd „That isn't a number 'ange'”).
   **Poprawka:** budowa linkuje kopię `libstdc++.a`, w której te symbole (oraz `_stat`, `_lstat`) są przemianowane
   (`objcopy --redefine-sym`) na funkcje i tablicę z `port/amiga/src/amiga_start.c`. Dotyczy każdego portu C++ na
   tym obrazie Dockera z `-mcrt=nix20`.
2. **Globalne obiekty, których konstruktory nie wracają** (program wisiał przed `main`): `std::regex` w
   `video/shaders.cpp` (plik zastąpiony przez `port/amiga/src/shaders_amiga.cpp`, bez shaderów) i `std::random_device`
   w `stratagus/util.cpp` oraz `network/netconnect.cpp` (na Amidze ziarno z zegara, łatka 0002).
3. **`std::filesystem`:** po poprawce `errno` działają operacje używane przez silnik (`tools/amiga/fsprobe.cpp`:
   `exists`, `is_directory`, `create_directories`, `file_size`, `directory_iterator`, `remove`, `absolute`,
   `current_path`). Nadal wisi `remove_all` (silnik go nie używa). `stat` dla ścieżki prowadzącej przez plik daje
   w libnix `EPERM` i `fs::exists()` rzucało wyjątek → `amiw_stat()`: każdy nieudany `stat` to „nie ma pliku”.
   `fs::path` nie zna dwukropka: `is_absolute("RAM:x")` = fałsz, `absolute("data")` = `System:/data`,
   łączenie daje `AMIWDATA:/maps/...` – AmigaDOS to przyjmuje.
4. **SDL:** `SDL_timer.c` wymaga wątków także przy `SDL_THREADS_DISABLED` → cały zegar w `port/amiga/sdl/amiga_timer.c`.
   Sterownik dźwięku `dummy` wymaga wątku (brak dźwięku do czasu własnego sterownika).
5. **Szukanie ikony okna** w `/usr/share/pixmaps` wyłączone dla Amigi (łatka 0002).
6. **`getenv()` z libnix widzi tylko zmienne lokalne Shella (`Set`), nie globalne (`SetEnv`)** – skrypt używa `Set`.
7. AmiAgent: `run` czeka na koniec programu, więc przy zawieszonym programie agent nie odpowiada na `ping`,
   choć system żyje; programy mogące się zawiesić uruchamiać przez `start`.

Łatki na upstream: `0001` pomiar pętli gry, `0002` typy + `random_device` + ikona okna, `0003` ślad startu
(tylko z `-DAMIW_TRACE`).

## Pierwsze pomiary na Amidze 2 (A4000 + Warp 7060, 26.11.2026)

Program i dane testowe: `WorkSD:Games/AmiWargus-test` (dane: `tools/make_data_zip.py` → `amiw-data.zip`, 27 MB,
1365 plików, przesłanie 11 s, `UnZip` 35 s). Scena kontrolna: 8 AI, „Garden of war”, poziom 1, 900 cykli, sterowniki
SDL `dummy` (rysowanie do pamięci jest liczone, wysyłania obrazu nie ma), rysowanie tylko w pierwszych cyklach.
`SyncHash` w cyklach 300 / 600 / 900 = `1dc4c3f5` / `151fa4b4` / `5610f896` w każdym przebiegu; cykl 900 zgodny z PC.

Narzędzia: sondy `AMIW_BENCH` (łatka 0001, także 6 kroków AI) i **profiler próbkujący** `port/amiga/src/amiga_prof.c`
(z Diablo; `Set AMIW_PROFILE 1`, wynik `RAM:amiw-prof.txt`, zestawienie `sh tools/prof.sh [N]`).

| Zmiana | Czas całej sceny | ms na cykl: cykle 1–300 / 301–600 / 601–900 | AI (`AiForceManager`), ms na cykl | Uwagi |
|---|---|---|---|---|
| pierwsza działająca wersja, `malloc` z libnix | ~90 s | 93 / 89 / 64 | 69–80 | profil: `malloc` 34,5% + `free` 29,0% próbek |
| + `port/amiga/src/amiga_fastmalloc.c` (klasy rozmiarów, z Settlers) | ~45 s | 59 / 30 / 9 | 23 / 22 / 2,8 | `malloc`/`free` poza profilem; pamięć po wyjściu bez straty |

**Amiga 1 (A1200 + Warp 1260, ta sama scena, A/B jedno po drugim, 26.11.2026):**

| Zmiana | Czas całej sceny | ms na cykl: cykle 1–300 / 301–600 / 601–900 | `AiForceManager`, ms na cykl | Uwagi |
|---|---|---|---|---|
| A: szybki przydział pamięci, bez łatki AI | ~70 s | 73 / 43 / 8,7 | 38 / 36 / 2,7 | |
| B: + `patches/0004` (`AiForce::IsBelongsTo` bez tablicy 2049 liczników) | ~48 s | 34 / 7,6 / 6,0 | 0,04 / 0,05 / 0,05 | `SyncHash` w 300/600/900 bez zmian, cykl 900 = PC |

Przyczyna z łatki 0004: `IsBelongsTo` wołało `CountTypes()`, które przy każdym wywołaniu (wolna jednostka × 50
oddziałów × 8 graczy AI, co sekundę gry) przydzielało i zerowało `std::vector` z 2049 licznikami (8 KB, duży blok
z puli exec – stąd próbki w ROM-ie). Teraz liczony jest tylko potrzebny typ, bez przydziału; pod `#ifdef AMIWARGUS`,
żeby wzorzec PC został bez zmian.

Po obu zmianach logika na początku gry (58 jednostek): jednostki 1,2–1,5 ms + AI 0,4–1,9 ms + triggery 1,7–1,9 ms +
minimapa 0,64 ms ≈ **4,5–6 ms na cykl, czyli ok. 15–18% budżetu 33,3 ms**. Pierwszy okres (34 ms) zawiera 12 klatek
rysowania po ~0,45 s. Pamięć: `Avail FLUSH` przed i po dwóch przebiegach – różnica 25 KB Fast (w granicach szumu).
Do zrobienia: ta sama scena przez 30 minut gry (poziom 1 i 5) na Amidze, żeby zobaczyć koszt przy 200–500 jednostkach.

**Dłuższa gra na Amidze 1 (ta sama scena, bez ekranu, krok 1800 cykli = 1 minuta gry, 26.11.2026):**

| Minuta gry | Jednostek | ms na cykl, przed | ms na cykl, po łatce punktu zbiórki | `AiForceManager` ms na cykl, przed → po | Uwagi |
|---|---|---|---|---|---|
| 1–4 | 66–94 | 9,4–12,2 | 9,5–12,3 | 0,05–0,09 | |
| 5 | 101 | 21,9 | 22,1 | 0,09 | zapis automatyczny (co 5 min gry) – ok. 25 s |
| 7 | 127 | 18,9 | 12,8 | 6,4 → 0,2 | |
| 9 | 147 | **437** | **23,1** | **422 → 7,5** | początek szczytu AI |
| 10–12 | 165–180 | 346 / 148 / 104 | nie zmierzono (limit 5 min testu) | 321 / 133 / 88 → ? | |
| 13–17 | 171–190 | 15,9–27,3 | nie zmierzono | 0,13–0,17 | jednostki 9–17 ms na cykl |

`SyncHash` zgodny z PC we wszystkich punktach obu przebiegów (do cyklu 30 600 przed łatką, do 16 200 po niej).
Przebieg „przed” mógł być zakłócony pracą użytkownika na Amidze (czasy orientacyjne) i został zatrzymany po 36 minutach.

- **Szczyt AI = szukanie punktu zbiórki oddziału** (`AiForceRallyPointFinder`): dla każdego odwiedzanego pola mapy
  wołało `AiEnemyUnitsInDistance(…, 15)`, które przegląda 31×31 pól – do 16 384 × 961 odczytów pól na jedno szukanie;
  profil: 64% próbek w `SelectFixed<1, IsAEnemyUnitOf<true>>`, ok. 1,6 s na wywołanie `AiForceManager`.
  **Łatka 0004** (druga część): mapa „wróg w promieniu 15 pól” liczona raz na szukanie (`AmiwMarkEnemiesNear`).
  Zostaje ok. 28 ms na wywołanie (przegląd całej mapy raz na szukanie) – do dalszego ograniczenia, jeśli będzie trzeba.
- W tej samej łatce: `EnemyUnitFinder::Visit` przegląda jednostki bez budowania `std::vector` na każde pole
  (nie było to wąskie gardło – zmiana z błędnego odczytu profilu, wynik identyczny).
- **Błąd metody (do zapamiętania):** profil trzeba rozwiązywać symbolami z **tej samej budowy**, która działała na
  Amidze. Raz użyłem nowszej `stratagus.debug` i dostałem fałszywą funkcję (73% w `vector::_M_realloc_append`).
  `tools/prof_range.py` pokazuje, gdzie wewnątrz symbolu leżą próbki.
- **Logika jednostek rośnie liniowo:** ok. 55 µs na jednostkę na cykl (1,7 ms przy 66, 10 ms przy 190 jednostkach).
  Przy 500 jednostkach byłoby to ok. 27 ms, czyli prawie cały budżet – następny cel optymalizacji logiki.
- **Zapis gry trwa ok. 25 s** (zapis automatyczny co 5 minut gry zatrzymuje grę; w profilu `crc32` i `vfprintf`) –
  do poprawy (szybszy zapis, komunikat na ekranie) albo wyłączenia zapisu automatycznego na Amidze.
- W profilu przebiegu bez ekranu nadal 9% próbek to `SDL_MapSurface` (rysowanie co 256 cykli) – do drogi obrazu.
- **Testy na Amidze mają być krótkie (uwaga użytkownika):** `tools/bench_amiga.sh` zatrzymuje grę po
  `AMIW_BENCH_TIMEOUT` sekundach (domyślnie 300).

Pozostałe pozycje z Amigi 2 (µs na cykl, prawie bez zmian między przebiegami): jednostki 1600–2000 (58 jednostek), triggery
1750–2000, minimapa 65 na cykl (650 µs co sekundę), szukanie drogi ~140. **Jedna klatka rysowania (640×480, 32 bity,
droga upstreamu, bez wysyłania): ok. 0,45 s** (12 klatek w pierwszych 300 cyklach = 18 ms na cykl) – 240 razy wolniej
niż na PC, czyli dużo gorzej niż zgrubne 35–70×; to potwierdza, że droga obrazu musi być napisana od nowa.

Profil po zmianie przydziału (2258 próbek, w tym ładowanie): `SDL_MapSurface` 12,4%, `memset` 8,9%, wczytywanie
obrazów 6,7%, `ColorCycleSurface` 5,9%, `CGraphic::Flip` 3,9%, `SDL_CalculateBlit0` 3,7%; ok. 30% próbek poza kodem
gry w ROM-ie (`00f8xxxx`) – do wyjaśnienia (wywołania systemu: pamięć, pliki). `AiForceManager` w pierwszych 600
cyklach nadal 22–23 ms na cykl – do wyjaśnienia.

Stosunek PC → 68060 z tej sceny: logika jednostek 37 µs → 1,7–2,0 ms (ok. 50×), triggery Lua 33 µs → 1,8 ms (ok. 55×).
Mieści się w zakresie 35–70× z Syndicate Wars.

## Sterownik obrazu (26.11.2026)

`port/amiga/sdl/amiga_video.c` – sterownik SDL2 dla Picasso96. SDL ma stałą listę sterowników, więc plik definiuje
`DUMMY_bootstrap` (katalog `video/dummy` SDL nie jest budowany) i SDL nie wymaga łatki.

- **Ekran:** własny ekran RTG o rozmiarze okna gry (`p96BestModeIDTags`, głębie próbowane po kolei 32, 24, 16, 15),
  okno tła bez ramki. Jeden ekran na całe życie programu; zamykany w `VideoQuit` i przez `atexit` (wyjście przez `exit()`).
- **Klatka:** gra składa obraz w `TheScreen` (Fast RAM, 32 bity, bajty X R G B); `AMIW_PresentARGB()` wysyła go
  `p96WritePixelArray()`. Łatka 0002 w `RealizeVideoMemory` omija teksturę i renderer programowy SDL (dwie kopie 1,2 MB).
  **Na razie zawsze cała klatka** – bez listy zmian, bez przewijania w VRAM.
- **Zdarzenia:** IDCMP – mysz, przyciski, klawisze surowe → kody SDL (tablica), tekst przez `MapRawKey`;
  Ctrl-C i zamknięcie okna → `SDL_QUIT`.
- **Bez ekranu:** zmienna `AMIW_HEADLESS` (pomiary logiki); `run-bench ... ON` otwiera ekran.
- **Sprawdzone w WinUAE:** obraz gry poprawny (mapa, minimapa, panel, okno „Tips”); Ctrl-C (`stop stratagus`) kończy grę,
  ekran się zamyka, wraca Workbench.
- **Sprawdzone przez użytkownika na Amidze 1 (26.11.2026):** menu gry, klawisze i mysz działają; normalny start
  `Execute run-game <katalog>/ <katalog>/data` (`tools/amiga/run-game`).
- **Kursor sprzętowy:** kursor gry jest wskaźnikiem Intuition okna (`pointerclass`, 32 piksele szerokości, 3 kolory:
  obrazek kursora dzielony według jasności na ciemny / średni / jasny, każdy ze średnim kolorem swoich pikseli,
  kolory w pisakach 17–19 ekranu). Porusza nim karta, więc nadąża za myszą niezależnie od liczby klatek. Silnik ma
  do tego gotową drogę (`Preference.HardwareCursor`, `SDL_CreateColorCursor`); łatka 0002 włącza ją na Amidze po
  wczytaniu ustawień. Powód: przy ~6 kl./s rysowany kursor wlókł się za systemowym (uwaga użytkownika); po zmianie
  użytkownik potwierdził, że działa dobrze.
- Dźwięku nie ma.

### Pierwszy obraz na Warpie i czas klatki (Amiga 1, A1200 + Warp 1260, 26.11.2026)

Scena: początek gry 8 AI z oknem „Tips” na ekranie, 640×480, własny ekran RTG, rysowana każda klatka
(`run-bench … 150 50 0 scripts/singleplayer.lua ON`, limit 2,5 min). Obraz poprawny
(`docs/first-picture-amiga1-2026-11-26.png`, identyczny z WinUAE). Po wyjściu ekran zamknięty, `Avail FLUSH`
przed/po: +65 KB Fast (bez straty).

| Zmiana | Rysowanie klatki (`UpdateDisplay`) | Wysłanie (`p96WritePixelArray`, cała klatka) | Mgła | Razem klatka | Kl./s |
|---|---|---|---|---|---|
| droga upstreamu + bezpośrednie wysyłanie | 445 ms | 44 ms | 3,4 ms | ~493 ms | ~2 |
| + `patches/0005` (SDL: paleta i tablice przeliczania) | **119 ms** | 44 ms | 3,4 ms | ~166 ms | ~6 |

- **Przyczyna (profil: 58% `SDL_MapSurface` + 16% pętle blitów):** silnik ustawia paletę czcionki przed **każdym
  znakiem** (`VideoDrawChar`) i kolory gracza przed każdą jednostką; `SDL_SetPaletteColors` zawsze podbija wersję
  palety, więc następny blit przebudowuje 256-elementową tablicę 8 → 32 bity, a `Map1toN` robi 4 dzielenia na kolor
  (ok. 0,4 ms na tablicę na 68060).
- **Łatka 0005** (tylko `__amigaos__`, wynik identyczny): te same kolory nie zmieniają wersji palety; `Map1toN`
  bez dzieleń, gdy modulacja = 255. `tools/build_amiga_inner.sh` bierze teraz także `third-party` z gita (`git archive`),
  żeby łatki na SDL nakładały się na czyste drzewo.
- Po łatce w profilu: 39% pętle blitów 8 → 32 bity SDL (`SDL_blit_1.c`, funkcje statyczne liczone pod poprzedni
  symbol), reszta rozproszona. Wysłanie całej klatki 1,2 MB = 27 MB/s.
- **Do zrobienia w drodze obrazu (kolejność wg zysku):** rysować i wysyłać tylko zmiany (teraz cała klatka co klatkę),
  pętle blitów z kluczem koloru w asemblerze / 8-bitowy bufor ramki z paletą zamiast 32 bitów, przewijanie w VRAM.
- Logika w tej scenie: jednostki 1,0 ms + AI 0,4 ms + triggery 1,8 ms na cykl.

**Podział klatki po łatce 0005** (ta sama scena, sondy `(d-…)` z łatki 0001, Amiga 1, `docs/bench-amiga1-frame-parts-2026-11-26.txt`):

| Część klatki | ms | Co to jest |
|---|---|---|
| czyszczenie całego ekranu | 18,8 | `FillRectangleClip` 640×480×4 = 1,2 MB przed każdą klatką |
| tło mapy (kafelki 8 → 32 bity) | 34,9 | widok ok. 15×15 kafelków 32×32 |
| jednostki, pociski | ~3,5 | kilka jednostek na początku gry |
| mgła wojny (rysowanie) | 0,4 | + 3,4 ms liczenia mgły poza `UpdateDisplay` |
| panel i paski (UI) | 28,1 | wypełniacze panelu, minimapa, zasoby, przyciski |
| widżety menu (guichan) | 33,1 | w tej scenie okno „Tips”; bez okna mniej |
| **rysowanie razem** | **119** | |
| wysłanie całej klatki na kartę | 44,5 | 1,2 MB, 27 MB/s |

Wniosek: nie ma jednej drogiej pętli – wszystko jest ograniczone przepustowością pamięci (30–65 MB/s) przy 4 bajtach
na piksel, a silnik rysuje i wysyła cały ekran w każdej klatce. Dwie drogi (decyzja użytkownika):

1. **8 bitów z paletą (ekran CLUT)** – jak oryginał (256 kolorów): 4 razy mniej bajtów w każdej z powyższych pozycji,
   cykl kolorów przez paletę karty zamiast przemalowywania. Wymaga sprawdzenia miejsc silnika, które zakładają
   32 bity (mgła z przezroczystością, cienie, kursory, widżety) – większa przebudowa, największy zysk.
2. **Zostać przy 32 bitach i rysować tylko zmiany** – panel i tło mapy z pamięci podręcznej, wysyłanie zmienionych
   prostokątów, przewijanie w VRAM. Mniej ryzyka dla wyglądu, ale każda zmieniona część nadal kosztuje 4 bajty na piksel.

Niezależnie od wyboru: czyszczenie całego ekranu przed klatką (18,8 ms) jest do usunięcia, bo mapa i panel zakrywają ekran.

**Decyzja (użytkownik przez koordynatora, 26.11.2026):** cel to grywalność na Warpie; obraz drogą 2 – 32 bity,
rysowanie i wysyłanie tylko zmian, co najmniej 15–20 kl./s w zwykłej potyczce. Kolejność prac: sterowanie → szybkość
obrazu → dźwięk → przebieg gry (menu, potyczka, kampania, zapis) → ikona i Tool Types. Lokalny commit po każdym
sprawdzonym kroku (własne repozytorium projektu, bez danych gry i zrzutów ekranu), bez wysyłania.

### Kroki drogi obrazu (Amiga 1, A1200 + Warp 1260; `sh tools/frame_amiga.sh`)

Scena „menu” = początek gry z oknem „Tips”; scena „gra” = to samo po zamknięciu okna klawiszem Esc (zwykły obraz gry,
kilka jednostek). Czas w ms na klatkę.

| Krok | Scena | Rysowanie | Wysłanie | Klatka razem | Kl./s |
|---|---|---|---|---|---|
| po łatce 0005 (punkt wyjścia) | menu | 119 | 44,5 | 166 | 6,0 |
| 1. bez czyszczenia całego ekranu przed klatką | menu | 100 | 44,5 | 153 | 6,5 |
| 1. to samo | gra | 64–67 | 44,5 | 116 | 8,6 |
| 2. panel co 4. klatkę, na kartę tylko obszar mapy | gra | **45** | **33** | **85** | **11,8** |
| 3. przyrostowe rysowanie mapy (łatka 0006), wysyłanie zmienionych pól | gra, początek (58 jednostek) | **17** | **10** | **34** | **29** |
| 3. to samo | gra po 4 minutach (95 jednostek), `-ff 7200` | 21–23 | 12–13 | 41–45 | 22–24 |

- **Krok 1:** w działającej grze nie ma już `FillRectangleClip` całego ekranu (edytor zostaje bez zmian).
- **Krok 2:** panel, minimapa i paski (28 ms) rysowane co 4. klatkę, od razu po zdarzeniu myszy lub klawiatury
  i zawsze przy otwartym menu (górny widżet inny niż pusty kontener gry, `AmiwGameTop`). `TheScreen` nie jest
  czyszczony, więc w pozostałych klatkach piksele panelu zostają, a na kartę idzie tylko obszar mapy
  (`AmiwInvalidateOnly` → `AMIW_PresentRect`). Obraz sprawdzony zrzutem w WinUAE. W kroku 2 rysowanie = tło mapy 34 ms
  + jednostki 4 ms + panel średnio 6,7 ms.
- **Zostaje:** tło mapy 34 ms (kafelki 8 → 32 bity rysowane od nowa co klatkę) i wysłanie obszaru mapy 33 ms –
  następny krok to tło mapy z pamięci podręcznej i wysyłanie tylko zmienionych części.

**Krok 3 – przyrostowe rysowanie widoku mapy (27.11.2026, `src/include/amiw_incr.h`, łatka 0006 + części w 0001/0002):**

- Każde pole widoku (kafelek 32×32) pamięta sygnaturę tła: numer kafelka + wszystko, na co patrzy mgła kafelkowa
  (`CFogOfWar::AmiwCellSig`: stan widoczności, kafelek mgły, czarny kafelek). `TheScreen` nie jest czyszczony, więc pole
  z tą samą sygnaturą, którego nic nie przykryło, nie jest rysowane ani wysyłane.
- Klatka: (1) tło – tylko pola „brudne” albo ze zmienioną sygnaturą; (2) jednostki, pociski, cząsteczki, napisy,
  kursory – każde rysowanie do `TheScreen` oznacza przykryte pola jako brudne (`Touch`): `SDL_BlitSurface` w
  `graphic.cpp` / `font.cpp` / `cursor.cpp` przez `AmiwBlitSurface`, 31 prymitywów w `linedraw.cpp`,
  `BlitSurfaceAlphaBlending_32bpp`, `DrawSubCustomMod`; (3) mgła – tylko na polach narysowanych w tej klatce;
  (4) na kartę idą pola narysowane lub przykryte w tej klatce, jako poziome pasy (`ChangedRects` → `AMIW_PresentRect`).
- **Pola „spóźnione”:** obiekt, który wszedł na pole nierysowane w tej klatce, w pełnym rysowaniu jest przykrywany mgłą.
  Dlatego takie pole jest robione jeszcze raz w tej samej klatce: tło, wszystkie obiekty przycięte do pola, potem mgła
  (`ForEachLateCell`).
- **Panel:** pola, na które zachodzi panel (ramka przy krawędzi widoku, dymki), są pamiętane osobno (`panelNow`); gdy
  tło takiego pola zostało narysowane, panel rysuje się w tej samej klatce; pole, z którego dymek zniknął, dostaje nowe tło.
- Wszystko od nowa: przewinięcie widoku, zmiana geometrii, cykl kolorów palety (`ColorCycle`), otwarte menu (rysuje je
  biblioteka widżetów, bez oznaczania) i pierwsza klatka po jego zamknięciu, edytor, duża mapa.
- Warunki: jeden widok, kafelki = pola mapy, mgła `"fast"` (kafelkowa, domyślna w Wargusie) albo brak mgły; inaczej
  rysowanie pełne jak dotąd. Wyłącznik: zmienna `AMIW_INCR=0` (na PC włącznik `AMIW_INCR=1`).
- **Tryb porównania** `AMIW_INCR_VERIFY=<plik>`: po każdej klatce przyrostowej ta sama klatka jest rysowana w całości
  i porównywana pole po polu; różnice (pole, liczba pikseli, kolory, stan pola, co zrobiła mgła) idą do pliku.
  `AMIW_INCR_FULL=1` porównuje dwa pełne rysowania (wykrywa rzeczy, które zmieniają się przy każdym rysowaniu).
  Wyniki: PC – początek gry 1400 klatek, 11. minuta gry 1000 klatek: **0 różnic**; scena z mgłą
  (`scripts/amibench-fog.lua`, widok gracza AI) 2300 klatek: 11 klatek / 24 pola różnic, **identycznych także między
  dwoma pełnymi rysowaniami** (zachowanie silnika, nie błąd przyrostu); WinUAE (kod 68k) 900 klatek: **0 różnic**.
  `SyncHash` bez zmian.
- Błędy złapane trybem porównania: czyszczenie ekranu na PC (pola pominięte były czarne), brak mgły nad obiektem na
  polu „spóźnionym”, resztki okna menu w pierwszej klatce po jego zamknięciu.
- Udział pól rysowanych: początek gry ok. 27% pól widoku na klatkę; tło mapy 34 → 6 ms, wysyłanie 33 → 10 ms.
- **Ograniczenia / do zrobienia:** cykl kolorów odświeża cały widok (co kilkanaście klatek) – docelowo tylko kafelki
  z cyklicznymi kolorami; budynki i stojące jednostki są rysowane co klatkę razem z tłem pod nimi; przewijanie widoku
  rysuje wszystko (docelowo przesunięcie w VRAM); scena z mgłą nie była mierzona na Amidze (brak dobrej sceny bez
  gracza – do sprawdzenia w zwykłej grze); panel nadal 28 ms, gdy jest rysowany.
- Skrypty: `tools/frame_amiga.sh` (`-ff N` późniejszy stan gry, `-type 0` gra z graczem-człowiekiem, `-tips`),
  `tools/make_bench_fog_lua.py`, `tools/amiga/run-bench` (parametry: ekran, typ gry, liczba AI).

**Zawieszenia Amigi 1 w tym etapie (trzy resety, 27.11.2026) – czego się nauczyłem:**

1. Kod kursora sprzętowego zwalniał obiekty wskaźnika i pusty wskaźnik (Chip RAM) **przed** `CloseWindow()` i zaraz
   po `ClearPointer()`. Intuition używa wskaźnika jeszcze chwilę po zmianie, więc pamięć musi zostać ważna.
   Poprawione: zwalnianie dopiero po zamknięciu okna, kursory zwalniane w trakcie gry czekają do końca (`retired`).
   Czy to było przyczyną któregoś zawieszenia – nie udowodnione.
2. Budowa z wysyłaniem fragmentu przez `p96WritePixelArray(ri, SrcX = x, SrcY = y, …)` przestała odpowiadać agentowi
   na Warpie w ciągu kilkudziesięciu sekund (dwa razy, raz przy pierwszym uruchomieniu po resecie); w WinUAE ten sam
   kod działał. Po zmianie na wskaźnik do pierwszego piksela fragmentu i `SrcX = SrcY = 0` (ta sama postać wywołania
   co dla całej klatki) oraz **bez zrzutu ekranu przez AmiAgenta w trakcie gry** trzy przebiegi pod rząd są stabilne.
   Która z dwóch zmian pomogła – nie rozdzielone (każda próba to ryzyko resetu). Do tego czasu: bez `shot` na Amidze
   w trakcie gry z częściowym wysyłaniem; wygląd sprawdzać zrzutem w WinUAE albo przez użytkownika.
3. Skrypt pomiarowy po nieudanej budowie uruchomił starą wersję z Amigi – teraz bez gotowej budowy niczego nie startuje.
4. Test w WinUAE musi naprawdę przejść przez sprawdzany kod (pierwsza próba kończyła grę, zanim Esc zamknął okno).

### Krok 4 – gra z człowiekiem: przewijanie w pamięci karty, ekran 16-bitowy (27.11.2026)

**Dlaczego:** użytkownik zagrał potyczkę na Amidze 1 i ocenił obraz na „może 6 kl./s”. Wynik 29 kl./s z kroku 3 był ze
sceny bez gracza: mapa odkryta, widok stoi, mysz się nie rusza. Gry z człowiekiem nie mierzyłem. Pierwszy pomiar takiej
gry (`-type 0`) był dodatkowo zakłócony: wskaźnik stał w rogu ekranu i sam przewijał mapę – zmierzyło się przewijanie.

**Co pokazały liczniki** (program wypisuje je przy wyjściu, `RAM:amiw-out.txt`, linia `AmiWargus game frames`):
- przewijanie rysowało i wysyłało wszystko w każdej klatce (`view moved`), razem z panelem;
- przycisk „Menu” jest rysowany z arkusza o klatkach 300×144 (przezroczysta reszta leży nad mapą), więc 30 pól mapy
  liczyło się jako „przykryte panelem” i panel szedł przy każdym przewinięciu;
- ruch myszy nad mapą wymuszał panel w każdej klatce.

**Zmiany:**
- **Przewijanie kopią w pamięci karty** (`amiw_incr.h`, `BeginFrame`): gdy widok się przesunął, a geometria jest ta sama,
  stan pól przesuwa się o tyle kafelków, karta przesuwa obraz widoku (`AMIW_ScrollRect` → `ClipBlit` na własnym ekranie),
  a rysowane i wysyłane są tylko pola odsłonięte przy krawędzi i pola „brudne”. Bufor klatki w Fast RAM **nie jest
  przesuwany**: pole, które jest wysyłane, jest zawsze wcześniej rysowane w całości (tło, obiekty, mgła), więc starej
  zawartości bufora nikt nie czyta. Wyłącznik `AMIW_SCROLL=0`.
- **Ekran 16-bitowy** (`AMI_FindMode`: najpierw 16 bitów; `AMIW_DEPTH=32` wraca do 32): piksele są zamieniane z 32 na 16
  bitów przy wysyłaniu i zapisywane długimi słowami wprost do bitmapy ekranu (`p96LockBitMap`, tylko zapis; wzór: Diablo).
  `AMIW_VRAM=0` – przez mały bufor i `p96WritePixelArray`. Warp 7060: format `RGBFB_R5G6B5`.
- Przycisk panelu rysowany przycięty do swojego rozmiaru (łatka 0007).
- Ruch wskaźnika nad widokiem mapy nie wymusza panelu.
- Mgła kafelkowa obejmuje też ostatnią linię i kolumnę widoku (`DrawTiledLegacy`: `<=` zamiast `<`): gdy rząd kafelków
  zaczynał się dokładnie na ostatniej linii, zostawała na niej stara zawartość bez mgły (błąd upstreamu, wyszedł w
  trybie porównania).
- Klatka zaplanowana do wysłania nie jest pomijana przez `FrameSkip` (po przewinięciu na karcie następna na niej buduje).

**Tryb porównania** prowadzi teraz model pamięci karty: dostaje to samo co ekran (przesunięcie widoku, potem zmienione
pola) i jest porównywany z pełnym rysowaniem. PC (`AMIW_SCROLL=1 AMIW_BENCH_SCROLL=<kierunki>`): góra, góra-lewo,
dół-prawo, dół-lewo i widok stojący, razem 3500 klatek, 1474 przewinięte – **0 różnic**. WinUAE (kod 68k), przewijanie
po skosie, 300 klatek – **0 różnic**.

**Pomiary, Amiga 2 (A4000 + Warp 7060), ms na klatkę** (`tools/frame_amiga.sh -cfg … -type 0 -ais 2 [-scroll D]`):

| Scena | przed (32 bity) | po (16 bitów, blitter) |
|---|---|---|
| człowiek, mgła, 2 AI, widok stoi | 38 | 41 |
| człowiek, mgła, 2 AI, przewijanie w górę (widok prawie nieodkryty) | 96 | **30** |
| 8 AI, mapa odkryta, przewijanie w dół | nie mierzone | 31 |
| 8 AI, mapa odkryta, widok stoi | nie mierzone | 38 |

Amiga 1 przed zmianą miała te same liczby co Amiga 2 (38 i 97 ms); po zmianie nie była mierzona (niedostępna).

**Stojący widok jest o 3 ms wolniejszy** (wysyłanie 11,5 → 15,4 ms). Zapis wprost do bitmapy nic nie zmienił względem
bufora pośredniego, więc koszt to czytanie 32-bitowego bufora klatki z Fast RAM (ok. 210 ns na piksel, 72 tys. pikseli
na klatkę), a nie zapis na kartę. Z tych pikseli 37% to panel wysyłany co 4. klatkę, który też kosztuje 6,7 ms
rysowania na klatkę. Następny krok: panel częściami i tylko wtedy, gdy się zmienił.

**Narzędzia dodane:** `AMIW_BENCH_SCROLL=<1 góra, 2 dół, 4 lewo, 8 prawo>` (w pomiarze wskaźnik nie przewija mapy),
`frame_amiga.sh -scroll D -ais N`, `AMIW_INCR_SHOW=<prefiks>` (zrzut klatek i stanu pól), `AMIW_INCR_TRACE=a-b`,
`tools/amiga/run-skirmish` (potyczka od razu, bez menu).

**Do sprawdzenia:** menu główne – użytkownik nie mógł z niego uruchomić misji (nie odtworzone, brak opisu objawu).

### Krok 5 – panel rysowany i wysyłany tylko tam, gdzie się zmienił (27.11.2026)

**Punkt wyjścia:** panel (wszystko wokół widoku mapy) był co 4. klatkę rysowany w całości (27 ms) i w całości wysyłany
(ok. 23 ms), choć prawie się nie zmienia: 6,7 ms rysowania i ok. 5,7 ms wysyłania na klatkę.

**Sposób (`amiw_incr.h`, część „The panel”):**
- Wszystkie rysowania panelu przechodzą przez kilka funkcji: blity `graphic.cpp` / `font.cpp` (`AmiwBlitSurface`),
  31 prymitywów `linedraw.cpp`, `DrawSubCustomMod`, `BlitSurfaceAlphaBlending_32bpp`, minimapa. Każde wywołanie miesza
  liczbę zrobioną ze swoich argumentów (grafika, wycinek, pozycja, wersja palety, alfa; dla znaków zestaw kolorów
  czcionki; dla minimapy licznik jej przebudów) do bloków ekranu 32×32, które przykrywa.
- **Przejście „na sucho”**: te same funkcje, ale wracają przed dotknięciem piksela – powstają tylko liczby bloków.
  Gdy są takie same jak przy ostatnim narysowanym panelu, nic nie jest rysowane ani wysyłane.
- Gdy się różnią: panel jest rysowany **tylko w prostokącie zmienionych bloków** (blity przycina SDL, wywołania poza
  prostokątem są pomijane; prostokąt jest poszerzany, aż żadne wywołanie, którego nie da się przyciąć, nie leży na jego
  krawędzi – lista wywołań pochodzi z przejścia na sucho). Na kartę idą tylko bloki o zmienionych liczbach, bez części
  leżącej w widoku mapy.
- Cały panel jest rysowany, gdy coś z niego zachodzi na widok mapy (dymki), gdy prostokąt przekracza 1/3 ekranu, przy
  otwartym menu i w klatce po nim (wtedy też cały jest wysyłany).
- Wyłączniki do porównań: `AMIW_PANEL_ALWAYS=1` (rysuj zawsze), `AMIW_PANEL_WHOLE=1` (bez prostokąta).

**Tryb sprawdzający `AMIW_PANEL_VERIFY=<plik>`** (na Amidze, bo kod panelu jest tylko tam): (1) blok o tej samej liczbie
musi mieć te same piksele przed i po narysowaniu panelu; (2) panel narysowany w prostokącie musi być co do piksela
taki sam jak narysowany w całości; (3) przejście na sucho i narysowane muszą dać te same liczby. Amiga 2, gra z
człowiekiem 400 cykli i scena 8 AI po 4 minutach gry: 186 i 154 przejścia, 154 w prostokącie – **0 błędów**.

Co się zmienia w panelu podczas zwykłej gry bez zaznaczenia: napis „Cycle: N” (2 bloki, w każdym przejściu) i
minimapa (25 bloków, co kilkanaście klatek).

**Pomiary, Amiga 2 (A4000 + Warp 7060), ms na klatkę:**

| Scena | krok 3 (32 bity) | krok 4 (16 bitów, blitter) | krok 5 (panel) |
|---|---|---|---|
| człowiek, mgła, 2 AI, widok stoi | 38 | 41 | **31** |
| człowiek, mgła, 2 AI, przewijanie w górę | 96 | 30 | **20,5** |
| 8 AI, mapa odkryta, przewijanie w dół | – | 31 | **21** |
| 8 AI, mapa odkryta, widok stoi, po 4 min gry (97 jednostek) | – (Amiga 1: 41–45) | – | **35** |

W klatce stojącego widoku (31 ms) zostaje: tło mapy 6, obiekty i reszta mapy 4, obliczanie mgły 6, wysyłanie 9,5,
panel 2,4, reszta (logika, zdarzenia) ok. 3.

**Nie zmierzone:** gra z ruchem myszy i klikaniem (panel jest wtedy „należny” w każdej klatce, więc przejście na sucho
idzie co klatkę); Amiga 1 po krokach 4–5.

### Krok 6 – obliczanie mgły tylko dla widoku; stojące jednostki i budynki nie są rysowane (27.11.2026)

**Mgła (`CFogOfWar::Update`, `GenerateFog`):** tablica widoczności (`VisTable`) była co drugą klatkę liczona dla całej mapy
(128×128 pól, każde pole to odczyt `CMapField`), choć rysowanie czyta ją tylko dla pól widoku. Teraz w każdej klatce
jest liczona dla widoków z marginesem 2 pól (kafelek mgły patrzy na sąsiadów), a dla całej mapy tylko przed przebudową
minimapy (jedyny czytelnik całości; pętla główna woła `FogOfWar->Update(true)`). Koszt: 6,2 → 0,5 ms na klatkę.

**Obiekty (`amiw_incr.h`, `ObjState`; `map_draw.cpp`):** dotąd każde pole, na którym coś narysowano, było w następnej
klatce rysowane od nowa (tło, obiekty, mgła) i wysyłane – także pod stojącym budynkiem. Teraz:
- przed tłem idzie **przejście na sucho** przez rysowanie wszystkich obiektów widoku (jednostki, pociski, cząsteczki):
  wywołania rysujące nie dotykają pikseli, tylko mieszają liczbę ze swoich argumentów do pól, które przykrywają, i
  poszerzają prostokąt swojego obiektu;
- pole jest rysowane, gdy zmieniła się sygnatura tła, liczba obiektów pola albo coś narysowano na nim poza przejściem
  obiektów (napis, ramka zaznaczenia) – inaczej pokazuje ten sam obraz i nie jest ani rysowane, ani wysyłane;
- rysowane pola są łączone w prostokąty; dla każdego rysowane są tylko obiekty, których prostokąt w niego sięga,
  przycięte do niego. Pola „spóźnione” już nie powstają;
- grafiki w kolorach graczy: liczba bierze indeks koloru gracza zamiast wersji palety (paleta zmienia się przy każdej
  zmianie gracza, a w przejściu na sucho nie jest ustawiana).
- Wyłącznik `AMIW_OBJ=0`.

**Przy okazji (wyszło w trybie porównania na PC):**
- przy poprawianiu jednego pola prymitywy (paski życia) oznaczały też pola sąsiednie – oznaczanie jest teraz przycięte
  do poprawianego pola;
- pole dotknięte przez nakładkę (napis, ramka, rozkazy), którego bufor klatki jest nieaktualny po przewinięciu na
  karcie, nie jest wysyłane w tej klatce; następna rysuje je w całości (`DeferStaleCells`);
- kursor rysowany programowo (PC z myszą nad oknem) nie jest rysowany w trybie przewijania na karcie.

**Sprawdzenie:** tryb porównania na PC – gra z człowiekiem na stojąco i z przewijaniem, scena 8 AI po 4 minutach gry:
2700 klatek, **0 różnic**; `SyncHash` bez zmian (6d69846b / a6aa8968 / 58932f29 w cyklach 150 / 300 / 450).

**Pomiary, Amiga 2 (A4000 + Warp 7060), ms na klatkę:**

| Scena | krok 5 | mgła | mgła + obiekty |
|---|---|---|---|
| człowiek, mgła, 2 AI, widok stoi | 31 | 26 | **12** |
| człowiek, mgła, 2 AI, przewijanie w górę | 20,5 | 15,5 | 16 |
| 8 AI, mapa odkryta, przewijanie w dół | 21 | – | 19 |
| 8 AI, mapa odkryta, widok stoi, po 4 min gry (97 jednostek) | 35 | 33 | **18** |

Cała droga tego dnia dla gry z człowiekiem: widok stoi 38 → 12 ms, przewijanie 96 → 16 ms.
Liczniki sceny po 4 minutach gry: 355 klatek, 5971 pól narysowanych, 63609 pominiętych (8,6% pól na klatkę).

**Nie zmierzone:** gra z ruchem myszy, zaznaczaniem i klikaniem; duża bitwa (setki jednostek w widoku – przejście na
sucho rośnie z liczbą obiektów); Amiga 1.

### Krok 7 – przycięcia obrazu co sekundę (27.11.2026)

**Zgłoszenie użytkownika** po kroku 6 (potyczka na Amidze 2): „widać poprawę, ale jak chodzę postacią czy przewijam mapę,
są przycięcia obrazu tak około co 1 s”. Średnie z pomiarów tego nie pokazywały, więc doszedł **licznik odstępów między
klatkami** (wypisywany przy wyjściu: najdłuższe odstępy, liczba ponad 33 / 50 / 100 ms i lista odstępów ponad 30 ms po
cyklu 200 z przyczyną: 1 minimapa, 2 cały panel, 4 panel w prostokącie, 8 cały widok, 16 przewinięcie).

**Dwie przyczyny, obie co 30 cykli (1 s):**
1. **Cykl kolorów** (`ColorCycle`, Wargus ustawia `SetColorCycleAll(true)`): przestawiał palety wszystkich grafik
   8-bitowych i wymuszał narysowanie całego widoku i całego panelu. Teraz każda powierzchnia jest raz sprawdzana, czy
   ma piksel w cyklicznym kolorze (najwyżej 2 MB pikseli na krok), i tylko takie są przestawiane; zmiana wersji ich
   palety zmienia liczby wywołań rysujących, więc odświeża się tylko to, co je pokazuje. Kafelki mapy z cyklicznymi
   kolorami (woda) mają krok cyklu w drugiej części sygnatury pola (`sig2`, `AmiwTileCycleFlags`). Grafiki w kolorach
   graczy biorą do liczby kolory z początku zakresów cyklu.
2. **Przebudowa minimapy** (`CMinimap::Update`): 16 tys. dzieleń, tekstura mgły i mieszanie alfa całej minimapy, do tego
   pełne przeliczenie tablicy mgły – razem 42 ms. Teraz mgła jest nakładana przez trzy tablice na kanał (wynik co do
   piksela ten sam: sprawdzone porównaniem klatek PC), jedno dzielenie na wiersz; tablica mgły całej mapy jest liczona
   po 1/8 wierszy na klatkę. Przebudowa: 42 → 11 ms.

**Pomiary, Amiga 2, gra z człowiekiem (700 cykli na stojąco / 500 z przewijaniem):**

| | przed | po |
|---|---|---|
| odstępy ponad 30 ms po cyklu 200, widok stoi | 19 (co 30 cykli 47–52 ms) | 3 |
| odstępy ponad 30 ms po cyklu 200, przewijanie | 14 | 6 (30–36 ms, dwa po ok. 76–80 ms) |
| średnia klatka, widok stoi / przewijanie | 6,7 / 7,0 ms | 7,3 / 7,6 ms |

Średnia wzrosła o 0,6 ms: tablica mgły w plasterkach kosztuje 1,5 ms na klatkę (do zmniejszenia: 1/16 mapy na klatkę).

**Zostaje:** pojedyncze odstępy 76 ms w cyklach 278 i 367 oraz 170–240 ms w pierwszych 180 cyklach gry (26, 64, 83, 121,
178), w obu przebiegach w tych samych cyklach i bez żadnej z oznaczonych przyczyn – czyli zdarzenia logiki, najpewniej
grafiki i dźwięki wczytywane przy pierwszym użyciu. Do zbadania profilem.

**Szarpnięcia z pierwszych sekund gry (dalszy ciąg kroku 7, 27.11.2026):** licznik odstępów zapisuje teraz dla odstępów
ponad 60 ms zakres próbek profilera, które na nie przypadły (`tools/prof_gaps.py OUT PROFIL SYMBOLE`). Wynik: odstępy
170–240 ms co 19 cykli (= co 30 klatek) w pierwszych 180 cyklach to było **moje własne sprawdzanie grafik dla cyklu
kolorów** (2 MB pikseli na krok, 180 ms). Sprawdzanie wszystkich wczytanych grafik idzie teraz przed startem gry, jeszcze
pod ekranem ładowania (`AmiwColorCyclePrepare`, ok. 1,6 s), a w grze najwyżej 128 KB na krok dla grafik wczytanych
później. Amiga 2, gra z człowiekiem, 700 cykli: odstępy ponad 100 ms 9 → 1, ponad 50 ms 12 → 4, ponad 33 ms 20 → 6.

Zostają: jeden odstęp 182 ms w 7. cyklu gry (grafika większa niż limit kroku, sprawdzana w całości) i dwa po 75 ms
(cykle 278, 367) w logice gry: `UnitFindResource` → `TerrainTraversal` (robotnik szuka surowca przeszukiwaniem mapy).

### Profil prawdziwej rozgrywki (27.11.2026, Amiga 2, użytkownik gra potyczkę z 2 AI)

**Narzędzia:** `tools/amiga/run-profile` (potyczka z profilerem próbkującym i licznikami, `AMIW_BENCH_PLAY=1`: liczniki
tylko obserwują – pauza i mysz działają normalnie), `tools/prof_game.py OUT PROFIL SYMBOLE` (profil samych klatek gry,
bez ładowania i menu), `tools/prof_gaps.py` (co działało w odstępach ponad 60 ms). Symbole bez własnej nazwy trafiają do
poprzedniego symbolu: `SDL_GetTicks` = `AMI_Convert16` (zamiana na 16 bitów przy wysyłaniu), `SDL_CalculateBlit0` =
blity 8→32 bity (kafelki, sprite'y), `SDL_CalculateBlitN` = blity z alfą (mgła).

**Gra użytkownika** (`docs/play-amiga2-stats-2026-11-27.txt`): 8229 klatek, 207 s próbek. Odstęp między klatkami
średnio 22,2 ms; ponad 33 ms: 1026 (13%), ponad 50 ms: 487 (6%), ponad 100 ms: 89 (1,1%), najdłuższy 222 ms.
Pól mapy rysowanych 147 578 z 1,75 mln (8,4%); panel: 2484 przejścia na sucho, 1324 narysowane (939 w prostokącie,
318 w całości przy menu); przewinięć na karcie 505.

| Udział próbek | Co |
|---|---|
| 14,2% | zamiana pikseli na 16 bitów i zapis na kartę |
| 13,6% | blity 8→32 bity (kafelki i sprite'y) |
| 9,5% | blity z alfą (mgła) |
| 9,1% | tablica mgły całej mapy w plasterkach (`GenerateFog`) |
| ok. 12% | czekanie na następną klatkę (pętla zdarzeń, `__udivdi3` w `SDL_GetTicks64`) |
| 3,1% | tło mapy (pętla po polach) |
| reszta | logika jednostek, panel, minimapa, drobne |

W odstępach ponad 30 ms (lista z cykli 200–666) prawie zawsze był rysowany panel: w prostokącie (4) albo cały (2).
W odstępach ponad 60 ms: blity z alfą i 8→32 (panel, mgła) oraz `TerrainTraversal` / `ResourceUnitFinder` (szukanie
surowca).

**Sceny automatyczne tym samym buildem** (ms na cykl; ok. 1,6 klatki na cykl): człowiek na stojąco 17,7, z przewijaniem
12,8, 8 AI po 4 min 21,3 (`docs/bench-amiga2-profile-*.txt`).

**Wnioski – kolejność prac:** (1) panel przy zaznaczonej jednostce i ruchu myszy: kilka prostokątów zamiast jednego
obejmującego, tańsze przejście na sucho; (2) tablica mgły: 1/32 mapy na klatkę zamiast 1/8; (3) szukanie surowca;
(4) czekanie na klatkę bez 64-bitowego dzielenia.

### Sprostowanie: tempo logiki w Wargusie to 19 cykli na sekundę, nie 30 (27.11.2026)

`CYCLES_PER_SECOND = 30` to stała silnika, ale Wargus ustawia `SetGameSpeed(30)` (preferencja `GameSpeed = 30`), a
`game.cpp` liczy z tego `CyclesPerSecond = 30/100 * 30 + 30/3 = 19`. Przy domyślnej prędkości gry logika robi więc
**19 cykli na sekundę (52,6 ms na cykl)**, a obraz 30 klatek na sekundę – stąd stałe 79 klatek na 50 cykli (1,58) we
wszystkich pomiarach. Wcześniejsze zdania w tym pliku o „33 ms na cykl” dotyczą stałej silnika, nie gry z domyślną
prędkością; budżet klatki obrazu to 33,3 ms.

### Druga profilowana gra użytkownika i wnioski (27.11.2026, Amiga 2, build z commita 6990eee)

8782 klatki, 202 s próbek; odstępy ponad 33 ms: 1175 (15%), ponad 50 ms: 459 (6%), ponad 100 ms: 27 (0,4%; w pierwszej
grze 89). Tym razem zapisał się podział czasu na odcinki po 900 cykli (`docs/play-amiga2-bench-2-2026-11-27.txt`),
w ms na cykl, razem z czekaniem na klatkę:

| Cykle | jednostek | cykl | logika jedn. | mgła (tablica) | rysowanie | w tym mapa (tło / mgła) | panel | wysyłanie | czekanie |
|---|---|---|---|---|---|---|---|---|---|
| 0–900 | 32 | 31,1 | 0,9 | 1,2 | 13,4 | 7,2 (4,0 / 1,8) | 5,4 | 3,9 | 10,2 |
| 900–1800 | 36 | 45,5 | 1,1 | 1,2 | 26,3 | 20,1 (8,4 / 7,6) | 5,0 | 10,7 | 4,7 |
| 1800–2700 | 39 | 28,9 | 1,5 | 1,2 | 11,7 | 8,2 (4,5 / 2,2) | 2,7 | 3,3 | 9,8 |
| 2700–3600 | 41 | 32,1 | 1,7 | 1,2 | 15,3 | 11,3 (5,3 / 4,0) | 3,2 | 4,5 | 8,2 |
| 3600–4500 | 44 | 37,0 | 2,6 | 1,2 | 20,8 | 15,1 (5,7 / 6,8) | 4,6 | 5,5 | 5,7 |

(„cykl” poniżej 52,6 ms, bo w tym trybie gra nie czeka pełnego czasu – do sprawdzenia; ważny jest podział.)
Rysowanie i wysyłanie to 55–80% czasu cyklu; logika gry 2–4 ms. Pól mapy rysowanych: 39 na klatkę (17% widoku; w scenach
bez gracza 7). 1152 klatki rysowane w całości z powodu „menu” (w pierwszej grze 318) – do wyjaśnienia z użytkownikiem.
Profil funkcji: zamiana na 16 bitów 17%, blity 8→32 13,5%, blity z alfą 9%, tablica mgły 3,2% (było 9,1%),
`__umoddi3` + `__udivdi3` ok. 4% (licznik milisekund w pętli czekania – poprawione na arytmetykę 32-bitową).

**Kierunki:** nakładki na mapie (napisy, ramka zaznaczenia) są rysowane co klatkę razem z polami pod nimi – objąć je
liczbami jak obiekty; mgła na polach odkrytych, ale niewidzianych, kosztuje tyle co tło; panel według pomysłu
użytkownika (zasoby i minimapa rysowane przy zmianie wartości, bez sprawdzania całego panelu).

### Krok 8 – nakładki, mgła, panel według stanu (27.11.2026, po profilu prawdziwej gry)

1. **Nakładki na mapie** (napisy, ramka zaznaczenia, kursor budowania, rozkazy, dymek z nazwą jednostki): były rysowane
   po mapie w każdej klatce i „brudziły” pola pod sobą. Teraz wchodzą do przejścia na sucho jak obiekty (liczby pól) i
   są rysowane po mgle tylko na polach rysowanych w tej klatce (`amiwincr::S.overlays`, `AmiwDrawCursorOverlay`,
   `amiwViewOverlays` w `map_draw.cpp`). Do liczb pól dochodzi położenie siatki pól na ekranie – napis stojący na
   ekranie przy przewijaniu mapy to dla pola inny obraz (złapane trybem porównania: 95 klatek z różnicami).
2. **Mgła na polach odkrytych, niewidzianych, bez obiektów:** kafelek idzie od razu z kopii tilesetu o palecie
   zmieszanej raz z kolorem mgły (ta sama arytmetyka co `BlitRGBtoRGBPixelAlpha` SDL; klatki PC identyczne co do
   piksela), bez osobnego blitu z alfą (`AmiwFoggedTiles`, wyłącznik `AMIW_FOGFAST=0`).
3. **Kafelki krawędzi mgły** (`TiledAlphaFog->DrawFrameClipTrans`): alfa powierzchni + alfa pikseli szły przez
   `SDL_Blit_Slow`, ok. 1 ms na kafelek, z szukaniem procedury przy każdym wywołaniu. Kopia kafelków z krycią wpisaną
   w alfę pikseli idzie szybką procedurą; w sprawdzonej klatce obraz identyczny.
4. **Panel:** przejście na sucho nie co 4. klatkę, tylko gdy zmienił się znany stan (zasoby, żywność, punkty, licznik
   przebudów minimapy, położenie widoku, zaznaczone jednostki z punktami życia i akcją, przyciski, linia stanu,
   klawisze modyfikujące, pauza), po wejściu z myszy / klawiatury, co 16. klatkę dla reszty (paski postępu ze skryptów,
   licznik cykli) i co 4. przy pierścieniach zdarzeń na minimapie. Rysowanie w kilku prostokątach (krok wcześniej).

**Sprawdzenie:** tryb porównania na PC – scena walki z mgłą na stojąco i z przewijaniem, 8 AI po 4 minutach, gra od
początku w 4 kierunkach przewijania: **0 różnic**; `SyncHash` bez zmian. Tryb sprawdzający panel na Amidze 2: 0 błędów.

**Amiga 2, ms na cykl gry (19 cykli/s, ok. 1,6 klatki na cykl):**

| Scena | po profilu (c7e4afe) | teraz |
|---|---|---|
| człowiek, walka przy bazie, mgła, widok stoi | 17,7 | **11,4** |
| to samo z przewijaniem | 12,8 | **9,5** |
| 8 AI, mapa odkryta, widok stoi (98 jednostek) | 21,3 | **18,1** |

Odstępy między klatkami ponad 33 ms w scenie walki: 36 → 1 na 630 klatek. Rysowanie mgły 4,3 → 0,8 ms na cykl,
panel 2,3 → 1,1 ms na cykl.

**Nie zmierzone:** prawdziwa gra na tej wersji (mysz, zaznaczanie, budowanie); „klatki menu” z drugiej gry (1152)
niewyjaśnione.

### Trzecia profilowana gra i przewijanie nad zabudowanym terenem (27.11.2026, Amiga 2)

**Gra użytkownika na buildzie 59d128e** (`docs/play-amiga2-*-3-2026-11-27.txt`): 8181 klatek; odstępy ponad 33 ms 1123
(13,7%), ponad 50 ms 271 (3,3%; było 459), ponad 100 ms 9 (było 27). Klatek rysowanych w całości 45 (było 1152 – w
drugiej grze użytkownik miał otwarte menu), pól rysowanych 15 na klatkę (było 39). Lista odstępów ponad 30 ms: prawie
same klatki z przewinięciem (16) i panelem w prostokącie (4).

**Przyczyna:** liczby wywołań rysujących zawierały pozycję na ekranie, więc przy przewijaniu każde pole z obiektem miało
inną liczbę i było rysowane od nowa; do tego prostokąt widoku na minimapie przesuwa się przy przewijaniu, a blit minimapy
był nieprzycinany – cała minimapa rysowana i wysyłana.

**Zmiany:** liczby blitów (sprite'y, znaki, `DrawSubCustomMod`) nie zawierają pozycji; `ObjCall` dokłada pozycję
względem pola (dla panelu `PanelCall` dokłada pozycję ekranową). Stojący budynek ma więc tę samą liczbę pola po
przewinięciu. Prymitywy zostają przy pozycji ekranowej i położeniu siatki (ostrożnie). Blit minimapy jest przycinany do
prostokątów panelu.

**Scena pomiarowa była wadliwa:** przy `-ff` przewijanie działało już w trakcie przewijania czasu i pomiar zaczynał się
w rogu mapy na czarnym tle (stąd bardzo dobre „przewijanie” w krokach 4–8 dla scen z `-ff`). Teraz przewijanie zaczyna
się z rysowaną częścią przebiegu, a `AMIW_BENCH_SCROLL` z dodanym 16 zawraca co 40 cykli (24 = w prawo i z powrotem).

**Sprawdzenie:** tryb porównania na PC, przewijanie tam i z powrotem nad bazą (2 sceny × 2 kierunki, ok. 3000
przewiniętych klatek) i wcześniejsze sceny: **0 różnic**.

**Amiga 2, przewijanie tam i z powrotem nad bazą (nowa scena, brak pomiaru „przed”):**

| Scena | ms na klatkę | odstępy ponad 33 ms | pól rysowanych na klatkę |
|---|---|---|---|
| człowiek, walka, mgła (42 jedn.) | 16,6 | 16 z 630 | 27 |
| 8 AI, mapa odkryta (98 jedn.) | 24,2 | 84 z 630 | 29 |
| człowiek, widok stoi (dla porównania) | 7,2 | 1 z 630 | 6 |

W scenie 8 AI: tło z przejściem na sucho 6,4, obiekty i reszta mapy 3,1, panel 2,1, wysyłanie 6,7 ms na klatkę.
Dalej do zrobienia: przy przewinięciu o kilka pikseli rysowane i wysyłane są całe pola 32 px przy krawędzi – wystarczy
sam odsłonięty pasek.

### Przewijanie: rysowanie samego odsłoniętego paska (27.11.2026)

Pole przy krawędzi widoku, które po przewinięciu na karcie ma część przeniesioną kopią i część odsłoniętą, a poza tym
się nie zmieniło (sygnatura tła, liczba obiektów, nic nad nim), jest rysowane i wysyłane tylko w odsłoniętym pasku:
tło, obiekty, mgła i nakładki przycięte do paska (`S.strip`, `S.partial`, `S.part`, `CellPart`). Pola w rogu (pasek
pionowy i poziomy naraz) i pola nowe idą w całości. Wyłącznik `AMIW_NOSTRIP=1`.
Tryb porównania na PC: sześć scen przewijania, ok. 4300 przewiniętych klatek, **0 różnic**.

**Amiga 2, przewijanie tam i z powrotem nad bazą, ms na klatkę:**

| Scena | całe pola | pasek |
|---|---|---|
| człowiek, walka, mgła (42 jedn.) | 16,6 (16 odstępów ponad 33 ms) | 14,8 (13) |
| 8 AI, mapa odkryta, w poziomie (98 jedn.) | 24,2 (84) | 22,6 (58) |
| 8 AI, w pionie | – | 20,3 (26) |

Zysk jest mniejszy, niż zakładałem: w scenie 8 AI poza paskami rysuje się nadal ok. 20 całych pól na klatkę (pola z
obiektami przyciętymi przy krawędzi, pola w rogu, ruchome jednostki), a wysyłanie (5,4 ms) to głównie one.
`BltBitMap` wprost na bitmapie ekranu zamiast `ClipBlit`: bez różnicy (5,4 vs 5,5 ms wysyłania) – kopia w pamięci
karty nie jest kosztem; zostaje `ClipBlit`, `AMIW_BLTBITMAP=1` przełącza.

W klatce przewijania sceny 8 AI zostaje: tło z przejściem na sucho przez obiekty 5,8, obiekty 2,9, panel 2,1,
wysyłanie 5,4, logika i reszta ok. 6 ms.

### Klatka bez zmian w widoku mapy nie rysuje mapy (27.11.2026)

Obraz idzie 30 razy na sekundę, logika 19 razy, więc co trzecia klatka nie ma dla widoku mapy nic nowego. Taka klatka
pomija całe rysowanie mapy razem z przejściem na sucho (`amiwincr::SkipFrame`, `UpdateDisplay`). Warunki: od ostatniej
rysowanej klatki nie było cyklu logiki, zdarzenia myszy ani klawiatury (`AmiwInputSerialAll`, także ruch nad mapą),
przewinięcia (pozycja i przesunięcie widoku), kroku cyklu kolorów, zmiany napisów (`AmiwMessagesState` – napisy
przewijają się według czasu, w każdej klatce), prośby o narysowanie pola (`S.dirtySerial`: nakładki, panel, pola
odłożone), nie żyje żadna cząsteczka (ruszają się według czasu) i poprzednia klatka była przyrostowa. Wyłącznik
`AMIW_NOSAME=1`. Tryb porównania działa razem z tym (pominięta klatka jest porównywana z pełnym rysowaniem): pięć scen,
**0 różnic**; `SyncHash` bez zmian.

**Amiga 2:** pominięte 216–220 z 664 klatek w scenach stojących, 0 przy przewijaniu.

| Scena | przed (ms na cykl) | po |
|---|---|---|
| człowiek, walka, mgła, widok stoi | 11,4 | 10,4 |
| 8 AI, widok stoi (98 jednostek) | 18,1 | 17,3 |
| 8 AI, przewijanie nad bazą (ms na klatkę) | 22,6 | 22,6 |

Zysk ok. 1 ms na cykl: przejście na sucho jest tańsze, niż szacowałem (rysowanie w scenie 8 AI 7,5 → 6,7 ms na cykl).

### Czwarta profilowana gra; z czego składa się wysyłanie na kartę (27.11.2026, Amiga 2)

**Gra użytkownika na buildzie 16bc3ae** (`docs/play-amiga2-*-4-2026-11-27.txt`), 8241 klatek:

| Odstępy między klatkami | gra 1 | gra 2 | gra 3 | gra 4 |
|---|---|---|---|---|
| średnio | 22,2 ms | 22,5 ms | 21,5 ms | 19,7 ms |
| ponad 33 ms | 1026 (13%) | 1175 (15%) | 1123 (14%) | 651 (8%) |
| ponad 50 ms | 487 | 459 | 271 | 110 |
| ponad 100 ms | 89 | 27 | 9 | 6 |

Pól rysowanych 10,6 na klatkę + 2 jako pasek (gra 3: 15, gra 2: 39); klatek bez rysowania mapy 1476 (18%); przewinięć
na karcie 1364. Rysowanie 10–18 ms na cykl, wysyłanie 3–7 ms na cykl. Profil: zamiana na 16 bitów i zapis na kartę
17,7%, blity 8→32 13,5%, czekanie na klatkę ok. 12%.
Lista odstępów ponad 30 ms (cykle 200–540): głównie klatki z rysowaniem panelu w prostokątach (4), część bez
oznaczonej przyczyny (0), przebudowa minimapy (1, ok. 30 ms).

**Wysyłanie – co sprawdziłem (scena 8 AI, przewijanie nad bazą, 5,4 ms na klatkę):**
- kopia w pamięci karty: **0,8 ms** (nowy licznik `(p-scroll)`); `ClipBlit` i `BltBitMap` tak samo;
- obszary panelu: 0,5 ms (`(p-panel)`);
- blokada bitmapy raz na klatkę zamiast przy każdym obszarze (`AMIW_PresentBegin/End`): bez różnicy;
- reszta, ok. 4,1 ms, to pola mapy: ok. 23 tys. pikseli na klatkę, **ok. 180 ns na piksel**. To czytanie 32-bitowego
  bufora klatki z Fast RAM (4 bajty na piksel, małe prostokąty, wiersz po wierszu) i zapis 2 bajtów na kartę; według
  `WarpBench/README.md` sam odczyt i zapis dałyby ok. 90 ns na piksel, więc pętla zamiany ma jeszcze zapas ok. 1,5×,
  ale nie więcej. Mniej pikseli do wysłania daje więcej niż szybsza pętla.

### Tempo gry – zmierzone (27.11.2026, Amiga 2); poprawia wcześniejsze „sprostowanie”

Program wypisuje teraz, czego silnik żąda (`AmiWargus video sync`) i co osiągnął (`AmiWargus measured pace`).

- **Żądanie upstreamu:** częstotliwość odświeżania 60 (nie jest brana z trybu ekranu sterownika: `GetRefreshRate()`
  bierze 60, gdy jej nie zna), `CyclesPerSecond = 19` przy `SetGameSpeed(30)`, klatka co 16,67 ms.
- **Skutek pomijania cykli w `WaitEventsOneFrame` / pętli głównej** (`SkipGameCycle`, `SkipCycles = fps/19 − 1`): przy
  60 kl./s logika robi **ok. 38 cykli na sekundę**, nie 19 (symulacja tej arytmetyki: 60 Hz → 38, 50 Hz → 38,
  38 Hz → 38, 30 Hz → 30). Tak samo działa wzorzec na PC. Wcześniejsze zdania w tym pliku o 30 i o 19 cyklach na
  sekundę są błędne; pomiar: pusta scena 58,1 kl./s i 36,8 cykla/s.
- **W grze użytkownika** (gra 4) Amiga nie trzymała 60 kl./s: ok. 43–51 kl./s, a ponieważ cykle idą razem z klatkami,
  gra szła o 13–26% wolniej od nominału. Budżet klatki to było 16,7 ms, nie 33 ms.

**Zmiana:** na Amidze `RefreshRate = 38` (`GetRefreshRate()`, zmienna `AMIW_FPS`, opcja wiersza poleceń ma
pierwszeństwo): ta sama prędkość gry (38 cykli/s), **jedna klatka na cykl**, 26,3 ms na klatkę. Pomiar, pusta scena:
37,8 kl./s i 37,8 cykla/s.

**Czekanie na klatkę:** `SDL_Delay` przez `dos.library Delay()` miało ziarno 20 ms (klatka wracała do 20 ms za późno,
a czekania poniżej 20 ms nie było wcale – pętla kręciła się w miejscu). Teraz `timer.device` `UNIT_MICROHZ`
(zamykane także przez `atexit`). Pusta scena przy 38 kl./s: odstępy ponad 33 ms 636 → 109 z 2838; pozostałe to prawie
wyłącznie klatka z przebudową minimapy co 30 cykli (ok. 37 ms). `Avail` przed i po grze zakończonej Ctrl-C:
różnica 2 KB (do sprawdzenia osobno, razem z testem sprzątania).

### Piąta profilowana gra: 38 kl./s, jedna klatka na cykl (27.11.2026, Amiga 2, build 158198d)

`docs/play-amiga2-*-5-2026-11-27.txt`, 6430 klatek, mapa 128×128, 2 AI, 32–47 jednostek.

- **Tempo:** 34,4 klatki i 34,4 cykla gry na sekundę (żądane 38) – gra idzie z ok. 90% prędkości nominalnej.
  W grze 4 (60 kl./s żądane) było ok. 43–51 kl./s, czyli 27–32 cykle/s (72–85%).
- **Odstępy między klatkami:** średnio 29,1 ms (budżet 26,3); ponad 33 ms 1318 (20,6%), ponad 50 ms 239 (3,7%),
  ponad 100 ms 9. Spóźniona klatka nie jest nadrabiana (silnik liczy następny termin od spóźnionej), więc każda
  klatka ponad budżet zwalnia grę.
- **Praca na klatkę (= na cykl), odcinki po 900 cykli:** rysowanie 9,2–14,9 ms (mapa 5,1–10,7, panel 2,5–3,9),
  wysyłanie 2,8–6,3 ms, logika 2,0–3,4 ms, tablica mgły 0,8 ms; czekanie 5–13 ms. Średnio 15–21 ms pracy na 26,3 ms.
- Pól rysowanych 15 na klatkę + 2 paski; panel: 1995 przejść na sucho, 1414 narysowanych.
- Profil: zamiana na 16 bitów i zapis 19,3%, blity 8→32 19,1%.

**Koszt samych pomiarów:** liczniki czasu to ok. 16 odcinków na cykl = 32 odczyty zegara (`ReadEClock`, 0,52 µs na
Amidze 2 z łatką Warpa) = ok. 17 µs na cykl (0,06%); profiler próbkujący: 50 przerwań na sekundę; liczniki odstępów:
kilka odczytów zegara na klatkę. Razem poniżej 0,2% na Amidze 2. Na Amidze 1 (zegar bez łatki, 13 µs na odczyt) te same
liczniki kosztowałyby ok. 0,4 ms na cykl (1,5%) – tam mierzyć tylko w trybie pomiarowym.

### Pomijanie klatek i rzadsza przebudowa minimapy (27.11.2026, decyzje użytkownika)

**Pomijanie klatek** (`AmiwFrameSkipOn`, `AmiwFrameIsLate` w `sdl.cpp`; `DisplayLoop` w `mainloop.cpp`):
- termin następnej klatki to zawsze poprzedni termin + czas klatki, także po spóźnionej klatce (upstream liczył od
  spóźnionej i gubił czas);
- gdy w chwili, w której miałoby się zacząć rysowanie, termin bieżącej klatki już minął, gra wykonuje cykl logiki bez
  obrazu (bez `UpdateDisplay` i wysyłania; przewijanie, cykl kolorów i licznik klatek idą dalej), najwyżej dwie klatki
  pod rząd; nie przy pauzie i otwartym menu;
- zaległość ponad 3 klatki jest porzucana (gra wtedy zwalnia, zamiast zamrozić obraz);
- wyłącznik `AMIW_FRAMESKIP=0` (zachowanie upstreamu: gra zwalnia); nigdy w przebiegu `-b`, który nie czeka na klatki.

**Minimapa:** przebudowa obrazu minimapy (ok. 11 ms) co drugi raz, czyli ok. co 1,6 s zamiast co 0,8 s
(`AMIW_MINIMAP_EVERY=<n>`, 1 = jak upstream).

**Pomiar, Amiga 2** (`tools/amiga/run-pace`: gra w zwykłym tempie bez gracza, 8 AI, mapa odkryta, przewijanie tam
i z powrotem nad bazą, 2400 cykli):

| | bez pomijania | z pomijaniem |
|---|---|---|
| cykle gry na sekundę (cel 38) | 36,9 | 37,6 |
| klatki na sekundę | 36,9 | 36,5 |
| klatki nienarysowane | 0 | 73 z 2399 |
| odstępy ponad 50 ms | 29 | 6 |

Scena jest za lekka, żeby pokazać dużą różnicę (58–70 jednostek na początku gry); mechanizm działa: prędkość gry
zbliża się do 38, a brakujące 0,4 to porzucone zaległości po długich przycięciach logiki (160–210 ms).
Do oceny przez użytkownika w prawdziwej grze.

### Szósta profilowana gra: pomijanie klatek w prawdziwej grze; zatrzymanie przy autozapisie (27.11.2026, Amiga 2)

`docs/play-amiga2-*-6-2026-11-27.txt`, build 906c8e0, 251 s, mapa 128×128, 2 AI, do 53 jednostek.

- **Tempo:** 37,1 cyklu gry na sekundę (cel 38, 98%; gra 5 bez pomijania: 34,4 = 90%), 34,8 klatki na sekundę,
  576 klatek nienarysowanych z 9320 (6%).
- **Odstępy między narysowanymi klatkami:** ponad 33 ms 1114 (13%), ponad 50 ms 241, ponad 100 ms 8.
- **Zgłoszenie użytkownika: „gra się zatrzymała, myślałem, że to zawieszenie”.** Najdłuższy odstęp: **4,47 s w cyklu
  9001** – to autozapis (`Preference.AutosaveMinutes`, co `CYCLES_PER_SECOND * 60 * 5` = 9000 cykli, przy 38 cyklach/s
  co ok. 4 minuty); w `RAM:amiwuser/wc2/save` powstał `autosave.sav.gz` (48 KB). W czasie zapisu ekran stoi bez żadnego
  napisu. Do decyzji użytkownika: wyłączyć autozapis domyślnie albo zostawić z napisem na ekranie.
- **Wyjście z gry:** po wyjściu przez menu proces z otwartym ekranem był jeszcze widoczny ponad 25 s i zakończył się
  sam (Ctrl-C z AmiAgenta trafił już w pustkę). Zamykanie programu trwa więc kilkadziesiąt sekund z ekranem gry na
  wierzchu – wygląda jak zawieszenie. Do zmierzenia i naprawy w kroku „przebieg gry”.

### Bitwa do oglądania i zmiany na życzenie użytkownika (27.11.2026, Amiga 2)

**`tools/amiga/run-battle`:** maszyna przeciw maszynie na małej mapie (domyślnie „Nowhere to run”, 32×32, 4 AI), cała
mapa odkryta, pierwsze N cykli bez obrazu, potem zwykłe tempo z licznikami i profilerem; mysz przewija normalnie.

**Przebieg użytkownika** (`docs/play-amiga2-*-battle-2026-11-27.txt`, build 906c8e0, 397 s, cykle 12 000–26 600):
36,9 cyklu gry na sekundę, 33,6 klatki na sekundę, 1345 klatek nienarysowanych z 14 648 (9%).

| Jednostek | cykl (ms) | logika jednostek | AI | wyzwalacze | rysowanie | wysyłanie | czekanie |
|---|---|---|---|---|---|---|---|
| 40 | 26,3 | 1,1 | 0,3 | 1,5 | 7,7 | 3,2 | 11,7 |
| 62 | 26,3 | 1,9 | 0,4 | 1,4 | 7,6 | 3,2 | 10,8 |
| 86 | 26,3 | 3,6 | 0,5 | 1,5 | 7,8 | 2,6 | 9,5 |
| 103 | 26,3 | 4,2 | 0,9 | 1,4 | 10,0 | 4,2 | 4,8 |
| 119 | 27,3 | 5,0 | 2,9 | 1,4 | 9,8 | 3,9 | 3,6 |
| 126 | 33,2 | 8,2 | 7,3 | 1,4 | 8,8 | 3,5 | 3,1 |

Do ok. 100 jednostek gra trzyma 26,3 ms na cykl z zapasem 5–12 ms; przy 120–126 jednostkach zapas znika i w ostatnim
odcinku cykl trwa 33 ms (logika jednostek 8,2 i AI 7,3 ms). Autozapis w cyklu 18 001: 3,2 s.
**Zapas na dźwięk** (uwaga użytkownika): do ok. 100 jednostek 5–12 ms na cykl wolne; powyżej trzeba go wziąć z obrazu
(pomijanie klatek) albo z logiki.

**Zmiany na życzenie użytkownika:**
- licznik „Cycle: N” w panelu bez zaznaczenia usunięty (`mainscr.cpp`, tylko Amiga);
- cykl kolorów (woda) co trzeci raz, ok. co 2,4 s;
- tablica mgły całej mapy: 1/64 wierszy na klatkę (było 1/32);
- wskaźnik przy krawędzi ekranu przewija mapę z prędkością strzałek (`KeyScrollSpeed`, 4× szybciej niż domyślna
  prędkość myszy Wargusa; ok. 29 pikseli na klatkę). Tryb porównania na Amidze 2 z tym krokiem przewijania nad bazą:
  300 klatek, 261 przewiniętych, **0 różnic**.

### Dźwięk: efekty przez Paulę (27.11.2026); autozapis wyłączony

**Decyzje użytkownika:** autozapis wyłączyć; efekty teraz, muzyka z MIDI przeliczona na PC na gotowe próbki jako drugi
krok.

**Autozapis:** na Amidze `Preference.AutosaveMinutes = 0` (pętla główna); `AMIW_AUTOSAVE=<minuty>` włącza.

**Sterownik `port/amiga/sdl/amiga_audio.c`** (zajmuje miejsce sterownika „dummy” SDL: definiuje
`DUMMYAUDIO_bootstrap`, nazwa `paula`):
- `audio.device`, jeden kanał lewy i jeden prawy (mapa przydziału 3, 5, 10, 12), 8 bitów ze znakiem, mono – ten sam
  blok na obu kanałach; bufory w Chip RAM;
- SDL jest zbudowane bez wątków, więc sterownik „ma własny wątek” w rozumieniu SDL, a jest nim pętla gry:
  `AMIW_AudioPump()` wołane raz na klatkę z pompy zdarzeń sterownika obrazu miksuje (wywołanie zwrotne SDL_mixer)
  i dosyła bloki; w kolejce `audio.device` stoją 3 bloki (3 × 512 próbek przy 11 025 Hz = 139 ms), żeby dźwięk
  przetrwał wolną klatkę. Gdy gra nie pompuje dłużej (ładowanie, długie przycięcie), Paula dogrywa kolejkę i milknie;
- `BeginIO` wołane wprost przez wektor urządzenia (−30): `amiga.lib` nie wolno łączyć z libnix, a `SendIO` zeruje
  `io_Flags` (ginie `ADIOF_PERVOL`);
- sprzątanie także przez `atexit` (przerwane zapisy są odbierane, kanały oddane);
- `AMIW_NOSOUND=1`: urządzenie się nie otwiera, gra idzie bez dźwięku (sterownik musi istnieć, inaczej `SDL_Init` pada
  i program kończy się zaraz po starcie – tak było przy `SDL_AUDIODRIVER=dummy` po usunięciu sterownika „dummy”).

**Format (łatka 0008, `sound_server.cpp`):** `Mix_OpenAudio(11025, AUDIO_S8, 1, 512)`. Dźwięki gry to 297 plików WAV,
4,4 MB: 291 × 11 025 Hz 8 bitów mono, 4 × 22 050 Hz, 2 × 16 bitów. Przy 22 050 Hz SDL_mixer przeliczał wszystko na
starcie wolnym resamplerem SDL: **ładowanie 124 s zamiast 30 s**. Przy 11 025 Hz zostaje sama zamiana formatu.

**Pomiary, Amiga 2, scena 8 AI po 4 minutach gry (98 jednostek), przebieg `-b`:**

| | bez dźwięku | dźwięk 22 050 Hz | dźwięk 11 025 Hz |
|---|---|---|---|
| czas do startu pętli gry | 29,6 s | 123,6 s | **46,0 s** |
| ms na cykl | 12,3 | 13,1 | **12,7** |
| pompa zdarzeń z miksowaniem (ms na cykl) | 0,15 | 0,90 | 0,47 |

Miksowanie przy 11 025 Hz: ok. 0,3 ms na cykl przebiegu `-b`, czyli ok. 2,5% czasu procesora.
**Sprzątanie:** `Avail` (po `Avail FLUSH`) przed i po grze z dźwiękiem, zakończonej normalnie i przez Ctrl-C:
Chip RAM bez zmian (2 024 376 wolne), Fast RAM bez ubytku.

**Do zrobienia:** 16 s dłuższe ładowanie (odczyt i zamiana 297 plików – wczytywać przy pierwszym użyciu albo własna
zamiana U8→S8); ocena użytkownika, jak to brzmi (nie mam jak tego usłyszeć); przerwy w dźwięku przy przycięciach ponad
139 ms; muzyka; głośność i przełącznik w ustawieniach; narzędzia `frame_amiga.sh -sound`, `run-pace … NOSOUND`.

### Pierwsza gra użytkownika z dźwiękiem; kolejka dźwięku przy wolnych klatkach (27.11.2026, Amiga 2)

**Gra** (`docs/play-amiga2-*-8-sound-2026-11-27.txt`, build fc6d517, 415 s gry, do 72 jednostek): 37,0 cyklu gry na
sekundę, 34,9 klatki na sekundę, 858 klatek nienarysowanych (6%); bez zatrzymania na autozapis. Odcinki po 900 cykli
trzymają 26,3–26,7 ms na cykl przy 5,6–15,4 ms czekania. `SDL_MixAudioFormat` 1,4% próbek profilera.

**Licznik sterownika:** 12 467 bloków, 1268 „restartów po pustej kolejce”. Pomiar czasu bloków (nowe liczniki w
`amiga_audio.c`): blok wraca średnio 148 ms po wysłaniu (3 × 46 ms w kolejce), czyli Paula gra we właściwym tempie.
Restarty pochodzą z klatek wolniejszych niż kolejka: ładowanie (pompa zdarzeń co kilkaset ms) i **menu oraz okna
dialogowe, w których klatka trwa ok. 180 ms** (cały ekran rysowany i wysyłany co klatkę) – tam dźwięk rwał się przy
każdej klatce.

**Zmiana:** 6 miejsc w kolejce; zwykle stoją 3 bloki (139 ms), a gdy odstęp między pompami przekracza 60 ms, tyle, żeby
starczyło na dwa takie odstępy (do 6 bloków, 279 ms). Test z oknem porady otwartym przez cały przebieg (klatki
177 ms): 4741 bloków, **5 restartów** (przedtem jeden na klatkę).

**Do zrobienia przy menu (krok „przebieg gry”):** klatka w menu i w oknach dialogowych trwa ok. 180 ms.

### Muzyka: MIDI przeliczone na PC na próbki (27.11.2026, decyzja użytkownika)

Użytkownik ocenił efekty: „dźwięk brzmi dobrze”.

**`tools/make_music.sh`** (PC): 18 plików MIDI z danych gry → FluidSynth 2.6.1 z zestawem General MIDI Windows
(`C:/Windows/System32/drivers/gm.dls`; soundfontu `.sf2` na tym PC nie ma) → WAV 22 050 Hz stereo → ffmpeg: wyrównanie
głośności (`loudnorm`), obcięcie ciszy na końcu, **11 025 Hz, mono, 8 bitów ze znakiem, AIFF** – format, w którym
pracuje mikser gry, więc Amiga niczego nie przelicza. Wynik: `build/music/out/*.aiff`, 18 plików, 19 MB.
Pliki powstają z danych gry użytkownika i z zestawu instrumentów Microsoftu: tylko na Amigi użytkownika, nigdy do gita
ani do publicznego wydania (`build/` jest ignorowany). Pułapki: FluidSynth i ffmpeg nie otwierają w MSYS pliku z
apostrofem w nazwie („I'm a Medieval Man”) – skrypt pracuje na kopiach o prostych nazwach.

**Na Amidze:** pliki w `data/music/`, w `data/scripts/wc2-config.lua` `wargus.music_extension = ".aiff"`
(`tools/make_data_zip.py` robi jedno i drugie, gdy muzyka jest wyrenderowana). Silnik gra je przez `Mix_LoadMUS`
(strumień AIFF SDL_mixer, czytany z dysku po kawałku), kolejne utwory wybiera skrypt Wargusa (`MusicStopped`).

**Pomiar, Amiga 2, scena 8 AI po 4 minutach gry, przebieg `-b`:** bez dźwięku 12,3 ms na cykl, efekty 12,7, efekty
i muzyka **13,0**; pompa zdarzeń z miksowaniem 0,15 → 0,47 → 0,67 ms na cykl. W profilu widać strumień muzyki
(`SDL_NewAudioStream` 1,5%, `SDL_MixAudioFormat` 1,2%), komunikatów o błędzie odtwarzania nie ma. Czas ładowania bez
zmian (46 s).

**Do oceny przez użytkownika:** jak muzyka brzmi (11 kHz, 8 bitów, mono), głośność względem efektów.
**Do zrobienia:** głośność i wyłączniki w ustawieniach; odczyt z dysku w pętli gry może dać przycięcie przy wolnej
karcie SD (nie zaobserwowane); ewentualnie 22 kHz dla samej muzyki.

### Muzyka rwała się w menu z wieloma przyciskami (zgłoszenie użytkownika, 27.11.2026)

**Przyczyna:** menu i okna dialogowe rysują i wysyłają cały ekran w każdej klatce (180 ms i więcej, w oknie preferencji
dłużej niż 279 ms kolejki dźwięku), a dźwięk był dosyłany raz na klatkę.

**Zmiany:**
- **Menu bez zmian nie jest rysowane w każdej klatce** (`UpdateDisplay`): gdy nic nie wpisano, nie kliknięto i nie
  ruszono myszą, a otwarte jest to samo menu, rysowanie najwyżej co 400 ms; po każdym zdarzeniu wejścia od razu.
  Wskaźnik jest sprzętowy i na to nie czeka. `AMIW_MENU_ALWAYS=1` – jak dawniej. Skutek uboczny: rzeczy animowane
  w menu bez udziału gracza (np. przewijane napisy końcowe) odświeżają się 2,5 raza na sekundę – do sprawdzenia.
- **Dźwięk jest dosyłany także w środku długiej klatki:** przed i po rysowaniu okien (`UpdateDisplay`) i co 64 wiersze
  przy wysyłaniu szerokiego obszaru na kartę (`AMI_Send`).

**Test, Amiga 2,** okno porady otwarte przez cały przebieg: 1361 klatek menu pominiętych, **2 przerwy w dźwięku**
na 1232 bloki (pierwsza wersja: jedna przerwa na klatkę), blok wraca po 146 ms (kolejka normalnej długości), najdłuższy
odstęp między dosłaniami 233 ms.

### Muzyka w menu, druga poprawka (27.11.2026)

Po pierwszej poprawce w oknie preferencji muzyka dalej się rwała (liczniki sesji użytkownika: 350 przerw na
3056 bloków). Samo narysowanie okna z wieloma elementami trwa dłużej niż kolejka dźwięku, a wysyłanie ekranu menu
szło gałęzią bez dosyłania. Zmiany: dosyłanie dźwięku przy każdym elemencie okna (`gcn::Graphics::pushClipArea`,
łatka 0009), w gałęzi wysyłania ekranu menu (`AMI_Send`), kolejka do 8 bloków (372 ms). Następna sesja użytkownika
z menu: **32 przerwy na 5293 bloki**. Zostaje jedno zatrzymanie 3,7 s bez dosyłania (wczytywanie między ekranami).

### Język polski, menu bez Video, prędkość gry (prośba użytkownika, 27.11.2026)

**Polski.** Tłumaczenie wszystkich tekstów Wargusa (771) i komunikatów silnika (93): `port/wargus/pl_strings.py`.
`tools/make_scripts_amiga.py` robi z niego `translate/pl_PL.po` i `stratagus-pl.po` (sprawdza, że każdy tekst ma
tłumaczenie i te same `%s`, `%d`, `~|`), dopisuje „Polski” do `translate.lua` i zapisuje zmienione skrypty do
`build/scripts-amiga`; `tools/make_data_zip.py` nakłada je na dane.
- **Litery.** Czcionki gry mają stronę kodową 437, bez polskich liter (jest tylko „ó”). `tools/make_font_pl.py`
  składa 17 brakujących z tego, co czcionka ma (litera, akcent z „ó”, kropka z „i”, cedilla z „ç” jako ogonek,
  kreska dla „ł”; wielkie litery z akcentem są ściskane o 2 wiersze, tak jak własne „É” czcionki) i wpisuje je
  w wolne miejsca 0xC0–0xD0 pięciu czcionek; czcionka 7×6 jest narysowana ręcznie. Wynik (`build/overlay-fonts`)
  zawiera czcionkę Blizzarda: poza gitem, tylko w danych użytkownika.
- **Silnik** (`font.cpp`, łatka 0006): polskie litery idą na te miejsca, gdy wczytana czcionka je ma; inaczej
  zwykła litera bez znaku (dawniej „?”).
- Sprawdzone na Amidze 2 zrzutami: menu główne, opcje, preferencje. Nie sprawdzone: teksty w grze (przyciski
  rozkazów, komunikaty), ekrany kampanii, czcionki tytułów aktów. Teksty odpraw kampanii nie są w plikach `.po`
  i zostają po angielsku.
- Ustawienia testowej instalacji leżą w `RAM:amiwuser` – wybór języka ginie po restarcie Amigi (do zmiany razem
  ze startem z ikony).

**Menu Video usunięte** (`menus/options.lua`, oba menu opcji): wersja na Amigę ma jeden tryb 640×480; „Język”
przesunięty w jego miejsce.

**Game Speed.** Suwak i klawisze +/− zmieniają `CyclesPerSecond`; upstream przy 60 Hz daje wtedy
2 × `CyclesPerSecond` cykli logiki na sekundę (najwyżej 60). U nas stałe 38 klatek/s obcinało wszystko powyżej
ustawienia 30 – szybsze ustawienia nic nie robiły. Teraz liczba klatek idzie za ustawieniem (`GetRefreshRate`,
2 × `CyclesPerSecond`, 10–60; `AMIW_FPS` dalej wymusza stałą). Pomiar, Amiga 2, początek potyczki 8 AI
(`tools/pace_speed.sh`):

| Ustawienie | Cel (cykle/s) | Zmierzone cykle/s | Narysowane klatki/s |
|---|---|---|---|
| 10 | 26 | 26,0 | 26,0 |
| 30 (domyślne) | 38 | 37,7 | 37,3 |
| 60 | 56 | 53,1 | 30,1 |
| 100 | 60 | 55,9 | 25,9 |

Powyżej 30 gra przyspiesza kosztem obrazu (pomijanie klatek); w ciężkiej bitwie procesor nie utrzyma tych temp.

### Prędkość gry: góra 30, domyślnie 25; koszt ustawień z preferencji (27.11.2026)

**Prędkość (decyzja użytkownika):** suwak Game Speed kończy się na 30 (38 cykli/s), klawisze + i - też nie idą
wyżej (`GetRefreshRate`: `CyclesPerSecond` najwyżej 19), domyślnie **25 = 34 cykle/s** (29,4 ms na cykl; 35 się
nie da, tempo to 2 x liczba całkowita). Tabela wyżej (ustawienia 60 i 100) opisuje stan sprzed tej zmiany.

**Koszt ustawień** (`tools/pref_cost.py`, Amiga 2, początek potyczki 8 AI z mgłą, widok przewijany tam i z powrotem,
bez pomijania klatek, prędkość 25; ms na cykl, wyniki: `docs/pref-cost-amiga2-2026-11-27.txt`):

| Ustawienie | rysowanie | wysyłanie | razem cykl |
|---|---|---|---|
| jak ustawione (mgła „fast”, jeden widok) | 11,7 | 6,3 | 29,6 (czeka na takt) |
| rodzaj mgły „tiled” | 222 | 46 | 274 |
| rodzaj mgły „enhanced” (też z dwuliniową) | – | – | przebieg nie skończył się w 4 min |
| widoki 1 + 1 | 66 | 46 | 118 |
| widoki x4 | 69 | 46 | 120 |
| lepsze efekty wył., obrażenia wł., odbite budynki, kursor sprzętowy, prostsze celowanie wył., minimapa bez terenu | 11,7 | 6,3 | 29,6 |

Wnioski: inne rodzaje mgły i podzielony widok wyłączają rysowanie przyrostowe (cały ekran co klatkę) – do usunięcia
z menu. Ograniczenia pomiaru: scena bez walk, więc „obrażenia”, „lepsze efekty” i celowanie nie były naprawdę
obciążone; „mgła wojny wył.” nie zadziałała (start potyczki ustawia mgłę sam); styl zaznaczenia i rozkazy wymagają
zaznaczonych jednostek – nie mierzone.

**Usunięte z gry (decyzja użytkownika 27.11.2026):** z menu preferencji „Układ widoków”, „Rodzaj mgły wojny”
i „Mgła dwuliniowa” (`tools/make_scripts_amiga.py`, `menus/options.lua`); `stratagus.lua` ustawia zawsze jeden widok
i mgłę „fast” bez względu na plik ustawień; skróty Ctrl-V / Alt-V nic nie robią (`interface.cpp`, łatka 0010)
i nie ma ich w pomocy ani w poradach (`menus/help.lua`). Menu debugowania (tylko z włączonym debugiem) zostało bez
zmian. Sprawdzone zrzutem na Amidze 2. Do poprawy: „Hardware cursor” w preferencjach jest ucięty i nieprzetłumaczony
(nie ma go w plikach `.po` upstreamu).

### Z menu nie dało się zacząć gry (zgłoszenie użytkownika, 27.11.2026)

- **Puste listy map i kampanii:** silnik listuje katalogi przez `std::filesystem` (`ReadDataDirectory`), co na Amidze
  dawało puste listy – „Gra standardowa” bez pozycji, „Kampania” tylko z przyciskiem powrotu. Wcześniejsze testy
  startowały mapę z linii poleceń, więc tego nie pokazały. Teraz listuje `dos.library`
  (`port/amiga/src/amiga_dir.c`, `Lock`/`Examine`/`ExNext`; łatka 0011). Sprawdzone zrzutami na Amidze 2: lista gier
  standardowych (5 pozycji) i menu kampanii (Tides of Darkness, Beyond the Dark Portal).
- **„Gra wieloosobowa” zawieszała Amigę** (Software Failure 80000004, skok pod adres 0x2E – pusty wskaźnik; sieć nie
  jest przeniesiona). Przycisk usunięty z menu głównego (`guichan.lua` w `tools/make_scripts_amiga.py`).
- Zostają do sprawdzenia: `CclListFilesystem` i lista map w `netconnect.cpp` dalej używają `std::filesystem`
  (edytor map, sieć); „Wczytaj mod”, „Edytor map”, „Powtórka gry” nie były uruchamiane; pierwszy przycisk w menu
  kampanii ma ucięty napis; start misji kampanii i potyczki z menu nie był jeszcze przechodzony do końca.

### Start z ikony (prośba użytkownika, 27.11.2026)

- Program startuje bez argumentów: przy starcie z Workbencha (`argc == 0`) `AMIW_WorkbenchArgs`
  (`port/amiga/src/amiga_start.c`, wołane z `main`, łatka 0012) podaje `-d <katalog programu>/data`,
  `-u <katalog programu>/user`, `-W 640x480` (pełne ścieżki z `NameFromLock`), a wyjście silnika idzie do
  `RAM:amiw-out.txt` / `RAM:amiw-err.txt`, żeby libnix nie otwierał okna konsoli.
- Ikona `AmiWargus.info` (`tools/make_icon.py` z Settlers, kadr gry 76x70, 64 kolory, stos 1 000 000). Obrazek
  pochodzi z grafiki gry – w publicznym wydaniu trzeba dać własny.
- Ustawienia i zapisy przy starcie z ikony leżą na dysku (`user/`), więc wybór języka zostaje po restarcie.
- Test, Amiga 2: `wbstart` (OpenWorkbenchObjectA, z OpenDUNE) na `WorkSD:Games/AmiWargus-test/AmiWargus` – gra
  wstaje do menu głównego po polsku, na Workbenchu nie ma okna konsoli. Nie sprawdzone: rozmiar stosu w działaniu
  (`tc_SPUpper - tc_SPLower`), Tool Types (nie ma jeszcze żadnych), `Avail` przed i po.

### Linia statusu: zostawały kawałki starego tekstu (zgłoszenie użytkownika, 27.11.2026)

**Przyczyna:** rysowanie panelu samo zmienia to, co rysuje. `CButtonPanel::Draw` ustawia tekst linii statusu dla
przycisku pod wskaźnikiem, a jest wołane po `UI.StatusLine.Draw()`. Przebieg próbny widział więc stary tekst,
zaplanował prostokąty bez linii statusu, a przebieg rysujący miał już nowy tekst: rysowały się tylko znaki
zahaczające o zaplanowane prostokąty, a liczby bloków zapisywały się jak dla całego nowego tekstu (kolejny przebieg
nie widział różnicy). Tryb `AMIW_PANEL_VERIFY` to wykrywał (7 złych przebiegów na 120), ale sam przerysowuje panel
i maskował błąd na ekranie.

**Poprawka** (`UpdateDisplay`): gdy liczby bloków przebiegu rysującego różnią się od przebiegu próbnego, panel jest
w tej klatce rysowany jeszcze raz w całości. Licznik „partial panel passes redone whole” w `RAM:amiw-out.txt`.

**Test, Amiga 2** (potyczka, zaznaczony chłop, wskaźnik po kolei nad 6 przyciskami rozkazów, mysz wstrzykiwana
`mouse` z Diablo, zrzuty linii statusu): przed poprawką „BUDUJ:J DREWNO/ZŁOTO (H)”, „ATDUJ:J …”; po poprawce
każdy tekst czysty, 7 przebiegów przerysowanych w całości na 445.

### Wczytywanie: start programu i start gry (prośba użytkownika, 27.11.2026)

**Pomiar** (`AMIW_Stamp`, `port/amiga/src/amiga_loadwin.c`: czas każdego etapu i każdego pliku skryptu w
`RAM:amiw-out.txt`, linie „AmiWargus time:”), Amiga 2, potyczka 8 AI startowana z linii poleceń, z dźwiękiem:

| Etap | przed | po |
|---|---|---|
| skrypty Lua (ekran otwiera się dopiero po nich) | 28,0 s | 6,6 s |
| od otwarcia ekranu do początku wczytywania gry | 4,0 s | 3,9 s |
| mapa | 4,7 s | 4,2 s |
| grafiki jednostek, pocisków, konstrukcji | 8,9 s | 0,0 s |
| reszta | 1,6 s | 0,7 s |
| **razem do pierwszej klatki gry** | **47,3 s** | **15,5 s** |

**Zmiany:**
- **Dźwięki przy pierwszym użyciu:** `sound.lua` wczytywał 297 plików (15 s), a samo szukanie ich na dysku
  (`LibraryFileName`, kilka ścieżek na plik) to dalsze 7 s. Teraz zostaje krótka nazwa, plik jest szukany i czytany
  przy pierwszym odtworzeniu (`sound_server.cpp`).
- **Grafiki przy pierwszym użyciu:** opcja upstreamu `DYNAMIC_LOAD` włączona w budowie Amigi (jednostki, pociski,
  konstrukcje). Koszt: krótkie przycięcie przy pierwszym pojawieniu się typu jednostki albo dźwięku – w 600 cyklach
  testu najdłuższa klatka 74 ms, żadnej powyżej 100 ms. Do sprawdzenia w dużej bitwie.
- **Okno startowe na Workbenchu** („AmiWargus”, „Loading... NN%”, pasek liczony po plikach skryptów): pojawia się
  od razu po starcie, znika, gdy otwiera się ekran gry.
- **Ekran tytułowy:** upstream liczy czas w klatkach i w każdej wysyła cały ekran – 20 „sekund” trwało na 68060
  ok. 48 s i wyglądało jak wczytywanie. Teraz obraz jest wysyłany raz, czas jest rzeczywisty, a tytuł trwa 4 s
  (klawisz albo klik kończy od razu); czarna plansza przed nim usunięta (`tools/make_scripts_amiga.py`).
- Start z ikony, Amiga 2: ekran po ok. 10 s (z oknem postępu od pierwszej sekundy), menu główne przed 33. sekundą
  (poprzednio ok. 80 s).

**Zostaje:** `guichan.lua` 2,3 s, plik `.sms` mapy 2,3 s, `ui_pandora.lua` 2,1 s, 3,9 s między otwarciem ekranu
a wczytywaniem gry (czcionki, kursory, UI); postęp wczytywania mapy na ekranie gry (upstream pokazuje tylko napis co
0,5 s); filmy intro (`videos/logo.ogv`, `gameintro.ogv`) są na liście ekranów tytułowych, ale silnik na Amidze nie
ma odtwarzania wideo – do zrobienia osobno, z przerywaniem klawiszem Esc.

### Napisy przy wczytywaniu i przewijany tekst w menu (zgłoszenia użytkownika, 27.11.2026)

- **`ShowLoadProgress` na Amidze nic nie rysuje** (nazwy plików i katalogów na dole ekranu, decyzja użytkownika).
- **Przewijany tekst („Autorzy”, odprawy):** po ograniczeniu rysowania bezczynnych menu do 400 ms tekst skakał 2,5 raza
  na sekundę. Teraz `ScrollingWidget::logic` przesuwa tekst o 1 piksel co stałą liczbę klatek (co 2 przy 38 kl./s),
  klatki bez kroku nie są rysowane, a klatka z krokiem rysuje widżety tylko w polu tekstu (`AmiwGuiLimit`, każdy
  prostokąt przycięcia guisan jest do niego obcinany, łatka 0009) i wysyła na kartę tylko to pole.
  Pomiar, Amiga 2, ekran autorów 25 s: 368 klatek, rysowanie 50 ms na klatkę, 82 ms od klatki do klatki
  (ok. 12 kroków/s; cel 52 ms nie jest trzymany, bo samo rysowanie trwa 50 ms). Użytkownik: „jest ok”.
  Do ewentualnej poprawy: 50 ms rysowania pola 480×275 (tło 32-bit + etykiety).

### Przycięcia przy szukaniu surowców (27.11.2026)

**Przyczyna:** `UnitFindResource` zalewa mapę od robotnika (`TerrainTraversal`) i bierze kopalnię o najniższym koszcie
(czekający robotnicy, odległość od składu, przypisani robotnicy). Kończyło wcześniej tylko przy koszcie zero, więc
prawie zawsze odwiedzało wszystko w zasięgu – dla AI (zasięg 1000) całą mapę.

**Poprawka** (`unit_find.cpp`, łatka 0014): koszt kopalni nie zależy od przeszukiwania, więc najniższy koszt wśród
wszystkich używalnych kopalń jest znany z góry (jedno przejście po liście jednostek). Zalewanie kończy się na pierwszej
kopalni o tym koszcie – żadna znaleziona później nie mogłaby jej zastąpić (wygrywa tylko niższy koszt). Wynik ten sam.
Przełączniki: `AMIW_RESFIND=0` stare szukanie, `AMIW_RESFIND_VERIFY=1` oba naraz z licznikiem różnic.

**Test, Amiga 2** (`tools/amiga/run-res`: 8 AI, Garden of war, 16 000 cykli bez rysowania):

| | stare | nowe |
|---|---|---|
| wyszukań | 410 | 410 |
| średni czas wyszukania | 21,9 ms | 0,74 ms |
| najdłuższe | 72,0 ms | 2,6 ms |
| dłuższych niż 20 ms | 134 | 0 |
| różnic względem pełnego szukania | – | 0 |
| skrót stanu gry co 2000 cykli | wzorzec | identyczny |

Nie zmienione: `FindTerrainType` (szukanie lasu) kończy na pierwszym znalezionym polu, ale gdy lasu w zasięgu nie ma,
też zalewa cały zasięg. W tym teście AI rośnie z ok. 1 do 6–7 ms na cykl po cyklu 14 000 z innego powodu (nie
szukanie surowców) – do sprofilowania.

### Skok kosztu AI w dużej potyczce: punkt zbiórki oddziału (27.11.2026)

**Profil** (`tools/amiga/run-res ... PROF`, 8 AI, Garden of war, do cyklu 26 000 bez rysowania): między cyklem 14 000
a 20 000 AI kosztuje 6–7 ms na cykl, prawie wszystko w `(ai-force)`: `AiForceRallyPointFinder`.

**Przyczyna:** szukanie punktu zbiórki przyjmuje pole tylko wtedy, gdy nie ma przy nim wroga i leży w kole
o promieniu |odległość − 15| od dowódcy. Gdy dowódca stoi blisko wroga, takiego pola nie ma – ale zalewanie szło po
całej osiągalnej mapie, zanim się poddało. W grze testowej 310 z 331 wyszukań kończyło się niczym, po 72–94 ms każde,
a oddział pytał znowu i znowu.

**Poprawki** (`ai_force.cpp`, łatka 0004), obie z tym samym wynikiem:
- przed zalewaniem sprawdzane jest samo koło: gdy żadne jego pole nie jest wolne od wrogów, wynik „brak” jest znany
  od razu;
- oznaczanie okolic wrogów idzie po liście jednostek (jeden prostokąt na jednostkę), nie po wszystkich polach mapy.
Przełączniki: `AMIW_RALLY=0` stare zachowanie, `AMIW_RALLY_VERIFY=1` zalewanie i stare oznaczanie liczone obok,
z licznikiem różnic.

**Test, Amiga 2** (ten sam przebieg, 22 000 cykli; `docs/bench-amiga2-ai8-*-2026-11-27.txt`):

| | przed | po |
|---|---|---|
| średni czas wyszukania punktu zbiórki | 94 ms | 4,0 ms |
| najdłuższe | 104 ms | 7,7 ms |
| AI, cykle 14–16 tys. / 16–18 tys. / 18–20 tys. | 6,2 / 6,9 / 3,5 ms | 1,0 / 1,4 / 1,2 ms |
| cały cykl logiki, 16–18 tys. (165 jednostek) | 18,2 ms | 12,9 ms |
| nieudanych sprawdzeń (331 wyszukań) | – | 0 |
| skrót stanu gry co 2000 cykli | wzorzec | identyczny |

Następni kandydaci z tego samego profilu: `triggers` 1,8–2,5 ms w każdym cyklu (skrypty Lua: `GetNumOpponents`,
`CclGetPlayer`, `UnitTypeByIdent`), `UnitActions` 14% i `AStarFindPath` 11% próbek, `memset` 6,7%
(`TerrainTraversal::Init` przy każdym przeszukaniu).

### Szukanie drogi: czyszczenie tablic przed każdym wyszukaniem (27.11.2026)

**Fałszywy trop:** `triggers` 1,8–2,5 ms na cykl to koszt trybu testowego „komputer kontra komputer”
(`singleplayer.lua` sprawdza 15 graczy co cykl). W zwykłej grze (`tools/amiga/run-res0`, typ 0): 0,22 ms. Bez zmian.

**Profil zwykłej gry** (7 AI, do cyklu 20 000 bez rysowania): `UnitActions` 22,9% próbek, `AStarFindPath` 12,2%,
`memset` 7,1%. `memset` to `AStarCleanUp`: każde wyszukanie drogi, które nie kończy się prostym przypadkiem, zerowało
`AStarMatrix` (8 B na pole) i `CostMoveToCache` (4 B na pole) w całości – ok. 200 KB na mapie 128×128, także dla
drogi na kilka pól.

**Poprawka** (`astar.cpp`, łatka 0015): pola zapisane od ostatniego czyszczenia są notowane na dwóch listach i tylko one
są zerowane (całość, gdy list jest więcej niż pół mapy). Zawartość tablic po czyszczeniu jest taka sama.
`AMIW_ASTAR=0` – stare czyszczenie, `AMIW_ASTAR_VERIFY=1` – po każdym czyszczeniu sprawdzenie całych tablic.

**Test, Amiga 2** (8 AI, 22 000 cykli, `docs/bench-amiga2-ai8-astar-2026-11-27.txt`): 9391 wyszukań z czyszczeniem,
6 wyczyściło wszystko, 0 nieczystych tablic, skróty stanu gry identyczne. `(path)` 1,0–1,8 → 0,1–0,4 ms na cykl,
jednostki 8,7 → 6,8 ms, cały cykl logiki przy 183 jednostkach 13,2 → 11,2 ms.

**Razem dzisiejsze trzy poprawki logiki** (ten sam przebieg, szczyt przy 165 jednostkach, cykle 16–18 tys.):
18,2 → 10,8 ms na cykl.

Zostają w profilu: pętla po jednostkach (każda jednostka dotyka co cykl kilku linii pamięci: liczniki, zmienne
czarów, zapis historii synchronizacji), parsowanie liczb animacji z tekstu (`ParseAnimInt`, `from_chars`, `to_number`,
ok. 3,5% próbek), `UnitShowAnimationScaled` 3,5%.

### Drobne oszczędności w pętli jednostek; pierwszy pomiar logiki na Amidze 1 (27.11.2026)

- Linie rozkazów zaznaczonych jednostek zostają ćwierć sekundy po rozkazie (decyzja użytkownika; upstream 30 cykli,
  czyli 0,8–0,9 s; `mouse.cpp`, łatka 0016). Shift dalej pokazuje je cały czas.
- `ParseAnimInt`: zwykła liczba („frame 5”, „wait 3”) jest czytana od razu, a nie po całym łańcuchu testów liter
  i `std::from_chars` – w każdym kroku animacji każdej jednostki (łatka 0017).
- `RecordSyncDebugUnit`: historia do diagnozy rozsynchronizowania sieci nie jest zapisywana poza grą sieciową.
- Liczniki pracy szukania drogi w wyjściu programu („path search work”).

**Test, Amiga 1 (A1200 + Warp 1260), 8 AI, 22 000 cykli bez rysowania, poprzednia i nowa wersja jedna po drugiej**
(`docs/bench-amiga1-ai8-2026-11-27.txt`): skróty stanu gry identyczne między wersjami i z Amigą 2; logika przy
183 jednostkach 11,2 → 10,8 ms na cykl, jednostki 6,8 → 6,4 ms (ok. 3–4%). Amiga 1 i Amiga 2 dają w tym teście te same
czasy co do 0,1 ms.

**Szukanie drogi w liczbach:** 9391 wyszukań, średnio 24 kroki i 0,34 ms; 6 doszło do limitu 5120 kroków, 16 nie
znalazło drogi; najdłuższe 89 ms, 36 dłuższych niż 5 ms. Pojedyncze przycięcia do 89 ms zostają (wyszukania, które
dochodzą do limitu kroków) – skrócenie limitu zmieniłoby zachowanie gry, więc bez decyzji użytkownika nie ruszane.

### Pierwsza misja kampanii przeszła z menu do końca (użytkownik, Amiga 1, 27.11.2026)

Użytkownik: menu → kampania → misja 1 → wygrana → następna misja się wczytała → wyjście z gry; „było ok”.
Start `tools/amiga/run-play` (jak z ikony, z licznikami i profilerem). Pliki: `docs/play-amiga1-mission1-*-2026-11-27.txt`.

- **Tempo:** prędkość 23 (cel 31,25 ms na cykl). 13 z 15 okresów po 900 cykli: 31,2–32,9 ms; dwa: 35,4 i 37,2 ms.
- **Podział czasu** (12–19 jednostek): logika 0,5–1,0 ms, mgła 0,3–0,4, rysowanie 9–17 ms (tło mapy 5,5 ms),
  wysyłanie 2,3–6,9 ms, czekanie 10–18 ms. 1025 klatek pominiętych z 13 672.
- **Na co idzie rysowanie:** średnio 19,6 pola mapy na klatkę przez całą misję i ani jednej klatki bez rysowania mapy
  (`frames without map drawing 0`); profil: blity 8→32 bity 24% i zamiana na 16 bitów 23% próbek. Najbardziej
  prawdopodobna przyczyna: pola wody z cyklem kolorów (co trzeci krok cyklu) – do potwierdzenia przełącznikiem.
- **Odstępy między klatkami:** 12 405, średnio 33,5 ms; ponad 50 ms 699 (5,6%), ponad 100 ms 64; najdłuższe 335 ms
  (cykl 90: pierwsze rysowanie mgły), 210, 205, 179, 173 ms. Lista z profilem obejmuje tylko pierwsze 24 odstępy
  (do cyklu 904): 18 to samo rysowanie i wysyłanie, 4 pierwsze użycie grafiki, 1 mgła, 1 skrypt. Przyczyn późniejszych
  długich odstępów nie znam – licznik trzeba zmienić tak, żeby trzymał najdłuższe, nie pierwsze.
- **Wczytanie misji:** 5,3 s (pierwsza), 3,9 s (druga). Przewijany tekst odprawy: 52 ms od kroku do kroku.
- **Dźwięk:** 33 przerwy na 10 289 bloków; najdłuższa przerwa w dosyłaniu 3,7 s (wczytywanie).
- **Pamięć:** `Avail FLUSH` przed 213 788 152, po 213 661 432 wolnego Fast – 126 KB mniej; do sprawdzenia, czy rośnie
  przy kolejnych uruchomieniach.
- **Błąd licznika:** „measured pace” liczy tylko ostatnią pętlę gry (tu 12 cykli drugiej misji).

### Druga gra misji 1 z profilerem: skąd spowolnienia w środku gry (użytkownik, Amiga 1, 28.11.2026)

Build z łatkami po `b947481`: 48 najdłuższych odstępów z całej gry z próbkami profilera (wcześniej pierwsze 24),
grafiki jednostek z mapy czytane przed grą (`AMIW_PRELOAD`). Pliki: `docs/play-amiga1-run2-*-2026-11-28.txt`.

- **Odstępy:** 12 698, średnio 34,2 ms; ponad 100 ms 168. Z 48 najdłuższych 44 to odstępy po ~150 ms (148–166 ms),
  zbite w dwóch okresach: cykle 5255–6631 i 13422–14199 (oraz trzy około 8400). Inne: 344 ms (cykl 215, pierwsze
  rysowanie mgły), 219 ms (1243), 182 ms (5058).
- **Profil tych odstępów:** to samo co w zwykłej klatce – blity 8→32 bity (`SDL_CalculateBlit0/1`, kod bez własnych
  symboli) i zamiana na 16 bitów (próbki „SDL_GetTicks” +448…575 to statyczna funkcja za nim). Nic nietypowego (Lua,
  AI, ładowanie), tylko pełne narysowanie i wysłanie całego obrazu.
- **Liczniki:** pełnych klatek 367, z tego „widok się przesunął” 296 (w grze 27.11: 88); przewinięć na karcie 847.
  Okres 5400–6300: 41,3 ms na cykl (cel 31,25), rysowanie 21,4 ms (mapa 12,4, interfejs 7,9), wysyłanie 9,4 ms.
- **Wniosek:** spowolnienia to seria pełnych klatek przy ruchu widoku, którego nie da się zrobić przewinięciem na
  karcie: skok o ponad pół widoku (minimapa, wybór grupy) albo przesunięcie, gdy element panelu sięga w głąb widoku
  (`panelNow`). Którego przypadku dotyczyło – licznik tego nie rozróżnia; do dodania.
- **Pamięć** (`Avail FLUSH`, wolny Fast): przed 217 690 344, po pierwszym uruchomieniu (przerwane w drugiej misji)
  217 648 864 (−41 KB), po drugim 217 514 752 (−134 KB); największy blok 213,9 → 207,8 MB. Możliwy wyciek przy wyjściu –
  do sprawdzenia kilkoma uruchomieniami z rzędu.

**Trzecia gra, z licznikiem przyczyn** (`NoteMoveWhy` w `amiw_incr.h`, wypis „view moves without a scroll on the
card”; pliki `docs/play-amiga1-run3-*-2026-11-28.txt`). Użytkownik nie zauważył spowolnień i liczby to potwierdzają:
pełnych klatek po ruchu widoku 7 (wszystkie: element panelu przy lewej krawędzi widoku, komórki x 0–3), skoków 0;
przewinięć na karcie 1685; odstępów ponad 100 ms 15 (w drugiej grze 168), średnio 32,9 ms. Spowolnienia z drugiej
gry się nie powtórzyły, więc ich przyczyna (skok widoku czy panel) zostaje nieustalona; podejrzenie: przesuwanie
widoku przeciąganiem po minimapie, przy którym wolna pełna klatka daje jeszcze większy skok w następnej.
Pamięć: przed 217 514 752, po 217 525 312 (+10 KB) – tym razem bez ubytku.

### Klatka składana w 16 bitach (łatka 0018, 28.11.2026, prośba użytkownika)

Profil gry użytkownika: ok. połowa czasu pracy gry to dwie zamiany formatu – blity 8 → 32 bity (~5 ms na klatkę)
i zamiana 32 → 16 bitów przed wysłaniem (`AMI_Convert16`, ~4,8 ms). Teraz `TheScreen` ma 16 bitów R5G6B5, format ekranu
Warpa: grafika 8-bitowa idzie do niego przez tablicę palety (SDL `Blit1to2`), wiersze są tylko kopiowane do VRAM
długimi słowami (`AMI_Send16`). Linie i piksele silnik już miał w wersji 16-bitowej (`Video.Depth`). Mgła kafelkowa
(32-bitowe kafelki z alfą) idzie przez blit SDL ARGB → 565. Zmienna `AMIW_FRAMEBITS=32` przywraca klatkę 32-bitową
na ekranie 16-bitowym (dawna droga, ten sam program do porównań; `AMIW_DEPTH=32` to osobno 32-bitowy tryb ekranu RTG).
Narzędzia: `tools/depth_compare.sh`, `tools/depth_summary.py`, `frame_amiga.sh -depth 32 -full -dir`, `run-bench`
parametry `depth`, `drawall` (FULL = `AMIW_INCR=0`).

**Pomiar, Amiga 1 (A1200 + Warp 1260), człowiek z mgłą i 2 AI, 1200 klatek, ms na klatkę**
(`docs/depth-render16-*-2026-11-28.txt`; w testowym użytkowniku w `RAM:` wyłączone okno „Tips”):

| Scena | klatka 32 bity, ekran 16 (dotąd) | klatka 16 bitów (łatka 0018) | dla porównania: ekran 32-bitowy |
|---|---|---|---|
| każda klatka w całości (`AMIW_INCR=0`, jak po skoku widoku) | 111,4 | **72,3** | 95,5 |
| – rysowanie (tło mapy / panel) | 59,1 (14,9 / 25,4) | 52,4 (13,7 / 23,7) | 59,6 (15,4 / 25,2) |
| – wysłanie na kartę | 46,6 | **14,3** | 30,1 |
| widok stoi (przyrostowo) | 6,0 | 5,8 | 5,9 |

Pierwszy pomiar porównawczy (pliki `…-screen32-…`) przez pomyłkę włączał 32-bitowy tryb ekranu (`AMIW_DEPTH` wybierało
już tryb ekranu w `AMI_FindMode`); stąd osobna zmienna `AMIW_FRAMEBITS`. W scenach przyrostowych tego testu prawie nic
się nie rysuje (widok w nieodkrytym rogu, przewijanie od razu dochodzi do krawędzi mapy), więc różnicę w zwykłej grze
trzeba zmierzyć w grze użytkownika. Obraz: zrzut pełnej klatki poprawny, użytkownik: „wizualnie bardzo dobrze”. Jeden
zrzut z AmiAgenta (koniec przebiegu z przewijaniem) był szumem – prawdopodobnie zrobiony przy zamykaniu ekranu.

### Wariant 2: klatka i ekran 8-bitowe z paletą (gałąź `render8`, łatka 0019, 28.11.2026, prośba użytkownika)

`AMIW_FRAMEBITS=8`: `TheScreen` ma 8 bitów, ekran RTG też (CLUT); wiersze idą do VRAM jako bajty (`AMI_Send8`), paleta
do karty przez `LoadRGB32`, gdy się zmieniła. Ten sam program działa dalej w 16 bitach (domyślnie) i 32.
- **Paleta ekranu:** na starcie paleta lata (stałe kolory interfejsu – `ColorGreen`, `ColorRed`… – liczone raz w `sdl.cpp`,
  leżą pod tymi samymi numerami we wszystkich paletach gry, sprawdzone dla lata, zimy, pustkowia, tła menu i panelu); w grze
  ekran przejmuje paletę zestawu terenu (raz na zestaw), w menu paletę dużego obrazka tła (hak w `SDL_UpperBlit`). Grafiki
  z tą samą paletą idą jako kopie bajtów, inne przez tablicę najbliższych kolorów.
- **Najbliższy kolor:** w SDL szybkie szukanie dla palety ekranu (dokładne kolory z małej tablicy mieszającej, reszta z
  tablicy 15-bitowej RGB wypełnianej przy pierwszym użyciu): zmiana palety jednostki (kolory graczy) to 256 odczytów, nie
  65 tys. porównań. Także mieszanie przezroczystości (`BlitNto1PixelAlpha`) i kolor pełny → 8 bitów (minimapa,
  `Blit_Nto1_AmiwFast`; wcześniej przybliżenie 3-3-2 dawało minimapie inne kolory).
- **Mgła:** tablice „kolor palety przyciemniony mgłą” w 16 stopniach; obszar za mgłą i brzegi w szachownicę dwóch stopni
  (jak w oryginalnej grze na DOS – zrzut z filmu, użytkownik), bo przyciemniony kolor często nie ma bliskiego w palecie
  (pierwsza wersja: jednolita szarość i kwadratowe brzegi – zgłoszenia użytkownika). Szachownica liczona od pikseli mapy.
- **Wskaźnik myszy:** Intuition bierze na wskaźnik kolory 17–19 palety ekranu; przy wczytaniu każda grafika 8-bitowa dostaje
  w miejsce pikseli 17–19 najbliższy inny kolor swojej palety, a szukanie koloru ich nie wybiera (pierwsza wersja: wskaźnik
  w odcieniach zieleni – użytkownik).
- **Linie i piksele 8-bitowe** (`linedraw.cpp`), przezroczyste: mieszanie dwóch kolorów palety + najbliższy kolor.
- Zrzut AmiAgenta na ekranie 8-bitowym ma fałszywe kolory (nie czyta palety); kolory ocenia użytkownik na ekranie:
  „kolory są bardzo dobre, nie widzę różnicy”.

**Pomiar pełnej klatki** (Amiga 1, scena jak wyżej, `AMIW_INCR=0`, ms na klatkę): 32 bity 111,4 – 16 bitów 72,5 –
**8 bitów 56,1** (wysłanie 46,6 / 14,2 / **7,7**; tło mapy 14,9 / 13,8 / **9,4**). Jeden przebieg 8-bitowy dał 227 ms
(użytkownik ruszał myszą przy krawędzi – mapa się przewijała), jeden 67 ms przed poprawką mgły.

**Gra użytkownika, misja 1, Amiga 1, średnio ms na klatkę** (`docs/play-amiga1-run2/run3/run5-*`):

| | 32 bity (gra 2) | 32 bity (gra 3) | 8 bitów (gra 5) |
|---|---|---|---|
| rysowanie (mapa / tło mapy / panel) | 13,1 (8,5 / 5,4 / 3,8) | 11,9 (8,2 / 5,1 / 3,0) | **9,2** (5,5 / 3,3 / 3,1) |
| wysłanie na kartę | 5,1 | 4,8 | **0,7** |
| czekanie (wolny czas w klatce) | 12,9 | 13,0 | **19,8** |
| odstępy > 50 ms / > 100 ms | 809 / 168 | 510 / 15 | **265 / 7** |
| klatki pominięte | 1299 | 774 | **409** |

Wariant 16-bitowy w grze użytkownika jeszcze nie mierzony. Pamięć (`Avail FLUSH`, Fast) po kolejnych grach: 217 458 920,
217 500 080 – bez stałego ubytku.

**Poprawki po ocenie użytkownika (28.11.2026):** minimapa – silnik wpisywał kolor jednostki w formacie ekranu wprost do
32-bitowej minimapy (przy 16 i 8 bitach złe kolory: własne jednostki niebieskie, kopalnia niebieska), teraz przeliczany
(`minimap.cpp`, łatka 0018, także dla 16 bitów); w 8 bitach własne jednostki były potem brązowe (indeks 84 – zielony
dopasowany do szarej palety tymczasowej) – stałe kolory interfejsu są teraz liczone od nowa po każdej zmianie palety
ekranu (`AmiwMapFixedColors`). Log pokazuje, że paleta lata wczytuje się przy starcie ekranu, więc dokładna przyczyna
złego indeksu nie jest znana; po zmianie użytkownik: „było teraz OK”. Podpisy w okienku pod minimapą (100 → 84):
„na styk, ale się mieszczą”. Mgła w szachownicę: „bardzo dobrze”; wskaźnik: „ok”. Użytkownik zgłosi jeszcze kilka
poprawek.

### Ciężka scena 640×480 i 800×600, 8 i 16 bitów (Amiga 2, A4000 + Warp 7060, 28.11.2026)

`tools/res_compare.sh` (`frame_amiga.sh -ff 7200 -res WxH -depth D`): 8 AI na odkrytej mapie, 7200 cykli bez rysowania
(późna gra), potem 400 cykli rysowanych; pliki `docs/res-amiga2-*-2026-11-28.txt`. Ms na klatkę („klatka” zawiera też
logikę cykli bez klatek, porównywać w kolumnie):

| Scena | klatka | rysowanie | tło mapy | panel (`d-ui`) | wysłanie |
|---|---|---|---|---|---|
| 640×480, 16 bitów, przewijanie | 35,1 | 9,0 | 3,9 | 3,6 | 1,2 |
| 640×480, 8 bitów, przewijanie | 36,6 | 11,1 | 3,5 | 6,0 | 0,8 |
| – po poprawce minimapy | **35,2** | 9,8 | 3,5 | 4,9 | 0,8 |
| 800×600, 16 bitów, przewijanie | 37,3 | 11,1 | 5,2 | 3,6 | 1,6 |
| 800×600, 8 bitów, przewijanie | 39,4 | 12,9 | 4,7 | 6,1 | 1,0 |
| 640×480, 16 bitów, pełne klatki | 105,1 | 61,2 | 29,5 | 25,4 | 14,1 |
| 640×480, 8 bitów, pełne klatki | 104,5 | 67,4 | 21,1 | 40,8 | 7,7 |
| – po poprawce minimapy | **95,0** | 58,0 | 21,6 | 31,0 | 7,5 |
| 800×600, 8 bitów, pełne klatki | 131,5 | 89,3 | 36,1 | 44,1 | 12,6 |

- **Panel w 8 bitach wolniejszy niż w 16** (`d-ui`): minimapa (32 bity) szła piksel po pikselu przez szukanie koloru –
  teraz pamięć ostatniego koloru (`Blit_Nto1_AmiwFast`): 40,8 → 31,0 ms przy pełnej klatce. Reszta różnicy (31 wobec
  25 ms) do zbadania: prawdopodobnie grafiki panelu z inną paletą (kopie przez tablicę kolorów) – profil.
- **800×600** przy przewijaniu kosztuje ok. 2–3 ms na klatkę więcej (rysowanie +1,8 ms, wysłanie +0,2), pełna klatka
  +27 ms. W tej scenie klatkę wyznacza logika 8 AI (~25 ms), nie obraz.

### Decyzja: klatka i ekran 8-bitowe domyślnie (28.11.2026)

Użytkownik: „połącz render8 z main”. Gałąź `render8` połączona z `main`; bez zmiennej `AMIW_FRAMEBITS` gra składa
klatkę w 8 bitach na 8-bitowym ekranie RTG. `AMIW_FRAMEBITS=16` – klatka 16-bitowa (łatka 0018), `=32` – dawna droga
(32 bity, ekran 16-bitowy). Skrypty pomiaru: `frame_amiga.sh -depth 8|16|32` (domyślnie 8), `run-play … 16|32`.

### 800×600 w grze użytkownika (Amiga 2, 28.11.2026)

Start z ikony i skrypty startowe podawały `-W 640x480`: silnik bierze to za rozmiar okna, a port otwiera ekran RTG
w rozmiarze okna, więc przy 800×600 z menu Video ekran został 640×480 z obciętym obrazem (bez przycisków; po Ctrl-C
proces nie skończył się – reset Amigi 2, przyczyna zawieszenia nieznana, logu nie dało się odczytać). Teraz samo `-W`;
`run-bench` (`-W -v WxH`) tego błędu nie miał, pomiary 800×600 wyżej są ważne.

Misja 1, 8 bitów, średnio ms na klatkę (`docs/play-amiga2-800-*`; 640×480: gra 5 na Amidze 1):

| | 640×480 | 800×600 |
|---|---|---|
| rysowanie (mapa / tło / panel) | 9,2 (5,5 / 3,3 / 3,1) | 11,9 (8,8 / 5,0 / 2,4) |
| wysłanie na kartę | 0,7 | 1,1 |
| wolny czas w klatce | 19,8 | 16,2 |
| odstępy > 50 ms / > 100 ms | 265 / 7 | 442 / 14 |
| klatki pominięte | 409 | 460 |
| tempo | 30,2 kl./s | 30,1 kl./s |

Wyjście z gry bez zawieszenia; pamięć Fast przed 214 029 368, po 213 886 512.

### 960×540 (16:9) i drugi pomiar 800×600 (Amiga 2, 28.11.2026, prośba użytkownika)

Menu Video: 640×480, 800×600, 960×540. Warp ma tryb 960×540 (ekran 8-bitowy otwiera się). Na zrzucie AmiAgenta dolna
część ekranu (od ok. 395. linii) była nierysowana – do sprawdzenia, czy to błąd gry (układ interfejsu Wargusa przy
wysokości 540), czy zrzutu (długość wiersza bitmapy przy szerokości 960). Ciężka scena jak wyżej (`RUNS=… res_compare.sh
amiga2b`), 8 bitów, ms na klatkę (ten przebieg z łatką 0020; porównywać w obrębie tabeli):

| Scena | 640×480 | 800×600 | 960×540 |
|---|---|---|---|
| przewijanie: rysowanie / wysłanie | 7,8 / 0,7 | 9,6 / 1,0 | 9,9 / 1,0 |
| przewijanie: klatka | 27,9 | 30,1 | 30,7 |
| pełne klatki: klatka (tło mapy / panel / wysłanie) | ok. 95 (gra wcześniej) | 109,8 (35,1 / 30,2 / 12,3) | 115,9 (40,7 / 29,4 / 13,6) |

**Gra użytkownika w 960×540, misja 1 (Amiga 2, 28.11.2026, `docs/play-amiga2-960-*`):** rysowanie 14,1 ms (mapa 9,9,
tło 5,7, panel 3,0), wysłanie 1,3 ms, wolne 15,4 ms na klatkę; odstępy > 50 ms 448, > 100 ms 10; pominięte 551 klatek;
28,6 kl./s. Wyjście bez zawieszenia. Tryby 832×624 i 720×540 (pytanie użytkownika: 4:3 o tej samej liczbie pikseli /
gęstości) – gra kończy się zaraz po wczytaniu skryptów, czyli Warp nie ma takich trybów RTG (bez dodania ich w
ustawieniach trybów ekranu).

Ocena użytkownika: ekran aktu kampanii (rozjaśnianie, dźwięk) „super” – poprawka łatki 0021 działa; 960×540 – dół ekranu
narysowany, „ok”. Nierysowany dół na zrzucie AmiAgenta przy szerokości 960 to więc błąd zrzutu (długość wiersza), nie gry.

**Panel w 8 bitach (28.11.2026, Amiga 2, ciężka scena, pełne klatki):** profil 8 i 16 bitów – w 8 bitach dodatkowo
kopiowanie minimapy 32 → 8 bitów (`Blit_Nto1_AmiwFast`) i szukanie koloru (`SDL_AmiwFindFast`). Łatka 0022: minimapa
bierze indeks wprost z tablicy 15-bitowej. Panel 28,1 → **23,9 ms** (16 bitów: 23,0), rysowanie 54,6 → 50,4, klatka 84,6
→ 83,9 ms (16 bitów: 96,3). W zwykłej grze minimapa rysuje się rzadko, więc zysk dotyczy głównie pełnych klatek.

**Sprostowanie (28.11.2026): kolumna „klatka” w pomiarach z `-ff`** (`res-*`, tabele „Ciężka scena…” i „960×540…”
wyżej) była zawyżona: `tools/depth_summary.py` liczył kroki przewijania do przodu, w których gra rysuje pojedyncze klatki,
a logika liczy wszystkie 50 cykli. Teraz takie kroki są pomijane. Kolumny rysowania i wysyłania były dobre. Przeliczone
(8 AI, późna gra, ok. 95 jednostek, Amiga 2, 8 bitów, bez czekania na takt):

| Scena | 640×480 | 800×600 | 960×540 |
|---|---|---|---|
| przewijanie: klatka z logiką | **14,3 ms** (70 kl./s) | **16,3 ms** | **16,7 ms** |
| pełne klatki: klatka (po poprawce minimapy, 0022) | **67,7 ms** | 98,1 ms | 104,1 ms |

Logika w tej scenie: **6,5 ms na cykl** (jednostki 2,6, wyzwalacze 2,1, AI 0,6, szukanie drogi 0,05). Przy tempie 25
(29,4 ms na cykl) zostaje przy przewijaniu ok. 13–15 ms wolnego, także w 800×600 i 960×540. Wcześniejsze zdanie, że
w ciężkiej scenie „zapasu prawie nie ma, a logika AI to 18–20 ms”, było błędne.

### Sprzątanie po wyjściu – test pamięci (Amiga 2, 28.11.2026, wersja 0.70, 8 bitów)

Według planu (`Avail FLUSH` przed i po, kilka uruchomień, różne drogi wyjścia). Przed: Fast wolne 212 326 624,
Chip 1 968 176 (zajęte ok. 22,5 MB to system: Workbench, stos sieci, WarpSSL, AmiAgent). Bez `FLUSH` `Avail` pokazywał
ok. 32 MB zajęte – to biblioteki i czcionki w pamięci podręcznej systemu, `FLUSH` je zwalnia.

| Po | Fast wolne | Chip wolne | proces gry |
|---|---|---|---|
| gra 1 (koniec sam, 300 cykli) | 212 463 944 | 1 968 176 | brak |
| gra 2 | 212 461 832 | 1 968 176 | brak |
| gra 3 | 212 459 720 | 1 968 176 | brak |
| gra 4 (Ctrl-C w menu) | 212 468 168 | 1 968 176 | brak |
| gra 5 (Ctrl-C w menu) | 212 468 168 | 1 968 176 | brak |

Chip bez zmian, Fast po dwóch kolejnych wyjściach przez Ctrl-C identyczne; różnice po 2112 bajtów między grami 1–3 to
pliki wyników w `RAM:` (`amibench.txt`, `amiw-out.txt`, `amiw-prof.txt` zapisywane od nowa). **Wycieku nie ma.**
Wcześniejsze „32 MB zajęte” po grach to pamięć podręczna systemu, nie gra.

### Pełna klatka: kafelki terenu kopiowane wierszami (łatka 0025, 28.11.2026, Amiga 2)

Kafelki tła szły przez blit SDL z kolorem przezroczystym, piksel po pikselu. Z 384 kafelków zestawu tylko 21–29
(mgła) ma przezroczyste piksele. Na ekranie 8-bitowym kafelek nieprzezroczysty, którego kolory są takie same w palecie
ekranu, jest teraz kopiowany wierszami (`AmiwTileCopy`, `map_draw.cpp`). Cykl kolorów wody zmienia stale kilka kolorów
palety zestawu, więc zgodność sprawdzana jest dla każdego kafelka osobno (zbiór używanych indeksów; pierwsza wersja ze
sprawdzaniem całej palety nie działała wcale). `AMIW_TILECOPY=0` wyłącza.

Ciężka scena 640×480, każda klatka w całości: tło mapy 20,9 → **12,2 ms**, mapa 25,9 → 17,2, klatka 67,7 → **59,1 ms**.
W zwykłej grze skok widoku rysuje od nowa tylko mapę (panel dalej przyrostowo): mapa + mgła + wysłanie obszaru mapy to
teraz ok. 26 ms zamiast ok. 35 ms (w 32 bitach rano: ok. 150 ms). Obraz: kopia wierszy daje te same kolory co blit SDL
(kolory kafelka są te same w palecie ekranu) – do potwierdzenia okiem w grze. Numer wersji w menu głównym: „AmiWargus
0.70 (Amiga)” (`AmiwVersion()`, łatka 0024).

### Zgłoszenia błędów i zapis gry (28.11.2026, Amiga 1 i 2)

- **Help** (`port/amiga/src/amiga_bugreport.cpp`, łatki 0023, 0024; okno `port/wargus/amiw_report.lua`): gra się
  zatrzymuje, klatka jest rysowana od nowa w całości, obraz (`T:bugNNN-screen.png`, 8 bitów z paletą – prawdziwe
  kolory) i opis (`T:bugNNN.txt`: wersja, Amiga, ekran, mapa, cykl, słowa gracza) idą na serwer gier osobnym procesem
  (`amiga_report.c` z Diablo), wersja „AmiWargus-0.70”; potem pliki z `T:` są kasowane. Esc / Anuluj: nic nie idzie i nic
  nie zostaje. E-mail, adres serwera i ostatni numer w `user/wc2/report.ini`. Pierwsza wersja (szuflada `bugNNN` z zapisem
  gry) zmieniona na prośbę użytkownika. Użytkownik: „zgłoszenia dochodzą do serwera”.
- **Zapis gry był ucinany** (łatka 0026): `snprintf` z libnix oddaje najwyżej 32 767 znaków, a silnik zapisywał cały
  stan Lua jednym `printf("%s")` – każdy większy zapis kończył się w pół wiersza i nie dawał się wczytać („'=' expected
  near SetActiveTriggers”, gra wychodziła). Teraz stan Lua idzie do pliku przez `write()`; zapis po poprawce (blok Lua
  53 192 znaki) kończy się poprawnie, użytkownik: zapis i wczytanie działają. Stare, ucięte zapisy usunięte.
- Menu kampanii bez dodatku, gdy nie jest zainstalowany; pole opisu w oknie zgłoszenia na kilka wierszy.

### Zgłoszenie 28: zapis z okna zwycięstwa nie kończy misji (29.11.2026, wersja testowa 0.72)

- **Zgłoszenie (0.71):** „problem z save, cofa do poprzedniej misji i nie zalicza jej”, mapa `level01h`, 640×480 8 bitów.
  Użytkownik powtórzył na Amidze 1: po skończonej misji zapis (`auto_save.sav.gz`), po wczytaniu pierwsza plansza,
  a gra się nie kończy mimo spełnionych warunków.
- **Przyczyna (błąd upstreamu Wargusa, nie portu):** okno „You are victorious!” (`stratagus.lua`, `ActionVictory`) ma
  przycisk „Save Game (F11)”. Okno otwiera się bez czekania (`confirm:run(false)`), akcja wyzwalacza zwraca `nil`, więc
  silnik usuwa wyzwalacz zwycięstwa zaraz po otwarciu okna, zanim gracz naciśnie Save. Zapis ma
  `SetActiveTriggers(false, true)`: po wczytaniu misja 1 nie ma już warunku zwycięstwa i trwa bez końca, a kampania stoi
  na tej misji. Pobrane z Amigi 1 zapisy: `auto_save` (cykl 12989) – `false, true`; `koniec1` (12189, przed
  zwycięstwem) – `true, true`. Stan kampanii (`currentCampaign`, `position = 2`) jest w obu poprawny; zapis nie jest
  ucięty (kończy się modułem `triggers`, poprawka 0026 działa).
- **Poprawka** (skrypty Amigi, `tools/make_scripts_amiga.py`, `stratagus.lua`):
  1. okno zwycięstwa zwraca `true` – wyzwalacz zostaje do końca gry; zapis z okna ma `SetActiveTriggers(true, …)`
     i po wczytaniu okno zwycięstwa pokazuje się w pierwszym cyklu;
  2. najwyżej jedno okno naraz (`amiwVictoryOpen`, czyszczone przy końcu gry i na starcie każdej gry) – gdyby coś
     zdjęło pauzę przy otwartym oknie (na PC robi to przełącznik pomiarowy `AMIW_BENCH`), okna nie mnożą się co cykl;
  3. **odratowanie starych zapisów:** `SetActiveTriggers` (ostatnia linia każdego zapisu, po jednostkach) zostawia
     wyzwalacz zapisany jako usunięty, jeśli jego akcja woła `ActionVictory` (nazwa w `string.dump` funkcji) i jego warunek
     jest teraz spełniony. Inne usunięte wyzwalacze i zwycięstwo z niespełnionym warunkiem – usunięte jak dotąd.
     Zapisy z 0.71 (i z upstreamu) działają bez zmiany pliku.
- **Test na PC** (`sh tools/test_victory_save.sh upstream|fixed <zapis> [zapisz-jako] [ostatni cykl]`, wzorzec PC;
  skrypt testowy `tools/test_victory_save.lua` sam naciska przyciski okna, kampania zatrzymana na następnym kroku):

  | skrypty | zapis | wynik |
  |---|---|---|
  | upstream | `auto_save` użytkownika | brak zwycięstwa do cyklu 13600 (błąd odtworzony) |
  | upstream | `koniec1` → zwycięstwo w cyklu 13389, Save z okna | zapis `SetActiveTriggers(false, true)`; po wczytaniu brak zwycięstwa |
  | poprawione | `koniec1` → Save z okna | zapis `SetActiveTriggers(true, true)` |
  | poprawione | ten zapis / zapis upstreamu / **`auto_save` użytkownika** | okno zwycięstwa w 1. cyklu po wczytaniu (13390 / 13390 / 12990), jedno; wynik zwycięstwo, kampania idzie do kroku 3 (misja 2) |
  | poprawione | `game` (cykl 2998), `misja2` (misja 2) | brak fałszywego zwycięstwa, bez błędów Lua |

- **Amiga 1 (A1200 + Warp 1260, 29.11.2026):** wersja testowa 0.72 w `WorkSD:Games/AmiWargus-test` (program
  i nakładka skryptów z `build/scripts-amiga`; poprzednie w `old/`), zapis użytkownika `auto_save.sav.gz` skopiowany do
  `user/wc2/save` wersji testowej (oryginał w `WorkSD:Games/AmiWargus` bez zmian). Start `Execute run-b28 auto_save.sav.gz`
  (skrypt testowy w trybie `manual`: `LoadGame` jak z menu Wczytaj, dalej wszystko jak w grze, klawisze przez AmiAgenta).
  Wynik: okno porad (Esc) → log `saved victory trigger 1 kept (condition holds)`, okno „Gratulacje! Zwyciężyłeś!”
  w cyklu 12990 → V → ekran wyniku „Zwycięstwo!” → C → odprawa misji 2 „II. Ambush at Tarren Mill”. Zapis z 0.71
  odratowany samymi skryptami, bez zmiany pliku.
- Nie sprawdzone na Amidze: wczytanie przez menu Wczytaj myszą (ta sama funkcja `LoadGame`) i nowy zapis z okna
  zwycięstwa w 0.72 (sprawdzone na PC).

### Drzewa raz zielone, raz niebieskie (zgłoszenie użytkownika 29.11.2026, łatka 0027, wersja testowa 0.73)

- **Zgłoszenie (Amiga 1, 0.71/0.72):** „czasami jak uruchamiam grę kolor drzew jest zielony, a czasami niebieski; po zapisie,
  gdy są niebieskie, i ponownym wczytaniu są zielone”.
- **Przyczyna:** ekran 8-bitowy przejmował paletę kafelków mapy w `DrawMapBackgroundInViewport` (łatka 0019) **raz na
  powierzchnię zestawu terenu** (`static amiwAdopted` = wskaźnik). Grafika zestawu zostaje w pamięci podręcznej
  `CGraphic::New` (`GraphicHash`, `shared_ptr`) przez całe działanie programu, więc powierzchnia jest ta sama w każdej grze
  na tym samym zestawie. Między grami menu, odprawa i ekran wczytywania dają ekranowi paletę swojego obrazka tła
  (`AmiwBigPicture`). Tylko pierwsza gra po starcie programu miała więc kolory kafelków; każda następna gra na tym
  samym zestawie zostawała z paletą ostatniego obrazka, a mapa szła przez tablicę najbliższych kolorów tej obcej palety
  (drzewa niebieskie albo inne, zależnie od ostatniego obrazka – stąd „czasami”).
- **Poprawka (łatka 0027):** paleta kafelków jest przejmowana także wtedy, gdy paleta ekranu zmieniła się od ostatniego
  przejęcia (wersja palety SDL). W grze paletę ekranu zmienia tylko to przejęcie (obrazki tła tylko poza grą), więc
  nic nie dzieje się co klatkę. Log: `AmiWargus: screen palette from the map tiles` / `… (again)`.
- **Test w WinUAE** (A1200 060, RTG 8 bitów; `tools/test_palette_two_games.lua`: ten sam zapis `game.sav` użytkownika
  dwa razy w jednym uruchomieniu, między grami menu z obrazkiem tła):
  - 0.72: w drugiej grze mapa w tym samym miejscu narysowana innymi kolorami niż w pierwszej (zrzuty AmiAgenta mają
    fałszywe kolory, ale różnica w lesie jest wyraźna; błąd odtworzony);
  - 0.73: `screen palette from the map tiles` w grze 1 i `(again)` w grze 2, obraz drugiej gry taki sam jak pierwszej.
- Kolorów na prawdziwym ekranie (zielone drzewa w każdej grze) jeszcze nie sprawdził użytkownik na Amidze 1.
- Ta sama pamięć „raz na powierzchnię” jest w `AmiwTileCopy` (łatka 0025) i `AmiwTileCycles`: tam liczy się tylko treść
  pikseli zestawu, która przy tej samej powierzchni się nie zmienia, więc zostaje bez zmian.

### Brak trybu RTG dla rozmiaru z preferencji: 640×480 (łatka 0028, 29.11.2026)

- Użytkownik chciał zagrać w WinUAE w 960×540. Karta uaegfx w WinUAE bierze tryby z listy trybów monitora Windows
  (na tym PC nie ma 960×540), więc gra kończyła się zaraz po wczytaniu skryptów, bez słowa (tak samo na Warpie
  przy 832×624 i 720×540).
- Łatka 0028 (`script_ui.cpp`, `SetVideoResolution`) i `AMIW_ScreenModeExists()` w `amiga_video.c`: gdy nie ma trybu
  RTG dla rozmiaru z preferencji, gra bierze 640×480 i pisze w logu
  `AmiWargus: no RTG screen mode 960x540, the game uses 640x480`. Sprawdzone w WinUAE (gra w 640×480, ok. 30 kl./s).
- Próba dopisania 960×540 dla karty „UAE” w `Devs:Picasso96Settings` (prywatna kopia dysku systemowego WinUAE,
  dwa układy wpisu) nie dała trybu. Na polecenie użytkownika zarzucona, konfiguracja WinUAE przywrócona, kopia
  usunięta. 960×540 w WinUAE wymagałoby trybu dodanego w P96Prefs albo w systemie Windows.

### Wydanie 0.73 (29.11.2026, zgoda użytkownika)

Zawiera: zgłoszenie 28 (zwycięstwo z zapisu z okna zwycięstwa, odratowanie zapisów z 0.71), łatkę 0027 (paleta
mapy w każdej grze), łatkę 0028 (brak trybu RTG → 640×480). Historia wydań także po niemiecku
(`AmiWargus_release_de.txt`, dla okna WARP HUB).

## Decyzje

| Data | Decyzja | Kto |
|---|---|---|
| 26.11.2026 | „robić 1–4”, dane w `warcraft2/` – odczytane jako: wykonać kroki 1–4 fazy 0. Czy to także zgoda na propozycje 1–4 poniżej – do potwierdzenia | użytkownik |
| 26.11.2026 | **Sposób D**, port ze źródeł, łatki w `patches/` | użytkownik |
| 26.11.2026 | **Kompilator:** gcc z obrazu Dockera używanego w Diablo (C++17), nie bebbo 6.5 | użytkownik |
| 26.11.2026 | **Warstwa platformy:** natywny backend AmigaOS z własnym podzbiorem SDL2 (wzór: Diablo `port/sdl`) | użytkownik |
| 26.11.2026 | **Punkt startu: `master`** Stratagusa (f9e030b2c, 3.3.3) i Wargusa (24672aed) | użytkownik |
| 26.11.2026 | Testy na **Amidze 2** (A4000 + Warp 7060); Amiga 1 niedostępna | użytkownik |
| 28.11.2026 | **Zgłoszenia błędów pod klawiszem Help** (F10 to menu gry Warcrafta II); zgłoszenie idzie **tylko na serwer gier** – obraz i opis, bez zapisu gry, na dysku Amigi nic nie zostaje (odstępstwo od reguły szuflad `bugNNN` z PORTING_PLAN, faza 5) | użytkownik |
| 28.11.2026 | **Obraz 8-bitowy z paletą domyślnie** (gałąź `render8` połączona z `main`); 640×480 lub 800×600 do wyboru w menu Video | użytkownik |

### Propozycje do decyzji użytkownika (❓)

1. **Sposób D (port ze źródeł)**, upstream w `upstream/`, zmiany jako łatki w `patches/`.
2. **Kompilator:** gcc z obrazu Diablo (C++17 wymagane), nie bebbo 6.5. Alternatywa: starszy tag
   silnika z C++11 – traci się poprawki i zgodność z obecnym Wargusem.
3. **Warstwa platformy:** natywny backend AmigaOS (wzór: C&C `video_amiga.cpp`, Diablo – własny
   podzbiór SDL2), nie pełne SDL. Powód: reguły Warpa (bufor w Fast RAM, do VRAM tylko zmiany,
   nigdy odczyt VRAM, jeden ekran RTG na życie programu). Bez pomiarów – to propozycja, nie wynik.
4. **Źródła portu OS4:** w upstreamie ich nie ma. Użytkownik może poprosić autora (Steffen Häuser,
   adres w readme paczki OS4) – zaoszczędziłoby to szukania błędów big endian.
5. **Wyłączyć w pierwszej wersji:** Theora (filmy), OpenMP, StackTrace, shadery OpenGL, sieć, edytor.
6. **Punkt startu:** `v3.3.2` czy `master`.

## Ustalenia koordynatora WARP HUB (26.11.2026)

- Nazwa programu i szuflady krótka (`AmiWargus`), klucz katalogu `amiwargus`; nazwy plików ≤ 30 znaków z `.info`.
- W nazwie programu i ikonie nie używać słowa „Warcraft”; dane tylko z oryginalnej płyty użytkownika.
- Znane błędy kompilacji bebbo 6.5 (C&C `-O3`, OpenDUNE `-O2`) → od początku tryb porównania PC–Amiga.
- PC jest w sieci domowej (Amiga 1, RP4); Amiga 2 po przełączeniu przez koordynatora. RP4 tylko przez koordynatora.
- Commit i push tylko na słowo użytkownika.
- **`std::filesystem` (wzór z Diablo, niesprawdzone tutaj):** na Amidze go nie używać – ścieżki
  z dwukropkiem (`PROGDIR:`, `Work:Games`) traktuje jak zwykły znak. DevilutionX definiuje
  `DVL_NO_FILESYSTEM` dla `__amigaos__` (`Source/utils/stdcompat/filesystem.hpp`) i ma zamienniki
  w `Source/utils/file_util.cpp`. Dla Stratagusa: jedna cienka warstwa (exists, is_directory,
  create_directories, lista katalogu) nad 33 plikami z `std::filesystem`, z implementacją AmigaOS.
- **`<charconv>`:** sprawdzić w gcc z obrazu crosstools, czy jest `from_chars` dla liczb całkowitych;
  dla zmiennoprzecinkowych zapas `strtod`.
- Wzory w Diablo: `Diablo/docs/PORTING.md` (F0, kompilator), `Diablo/port/sdl` (podzbiór SDL2),
  `CMake/platforms/amiga.cmake` (bez sieci, format 8-bit, atrapa wątków).

## Ryzyka

Lista w `CLAUDE.md`. Dodane po przeglądzie kodu: C++17 na m68k (`std::filesystem`), klatka 32-bitowa,
brak obsługi big endian w całym silniku (zapisy, powtórki, PUD, sieć).

## Tabela wydajności

(pusta – pierwsze pomiary po fazie 3, tylko na prawdziwej Amidze)

## Znane różnice

(brak)
