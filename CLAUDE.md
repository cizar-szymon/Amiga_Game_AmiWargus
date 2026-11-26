# AmiWargus – Warcraft II na Amigę 68k (Stratagus + Wargus)

@C:/Workprojects/AmigaGAMES/PORTING_PLAN.md
@C:/Workprojects/AmigaGAMES/AmiAgent/AMIAGENT.md

Ogólne zasady, sprzęt docelowy, maszyny testowe, procedury i wydanie są w `PORTING_PLAN.md`.
Ten plik opisuje tylko to, co jest specyficzne dla tego projektu. Gdy coś tutaj różni się od planu,
obowiązuje ten plik, a różnicę trzeba zapisać w `docs/PORTING.md` (sekcja „Decyzje”).

Nazwa robocza: **AmiWargus**. Ostateczną nazwę (program, szuflada, ZIP) wybiera użytkownik.

---

## Cel

- **Warcraft II: Tides of Darkness** (i dodatek **Beyond the Dark Portal**) na Amigę z 68040/68060
  i RTG. Gra działa na silniku **Stratagus** z zestawem danych i skryptów **Wargus**.
- Obraz: domyślnie **640×480** jak w oryginale, ekran RTG albo okno na Workbenchu. Głębię kolorów
  (8 bitów z paletą albo 16 bitów) wybrać w fazie 0 po pomiarze na Warpie (`WarpBench/README.md`).
- Kolejność: najpierw gra jednoosobowa (kampanie i potyczki z AI), potem ewentualnie gra przez sieć.
- Wydajność: logika w pełnym tempie silnika przy prędkości gry „normal”. Liczbę cykli logiki na
  sekundę sprawdzić w kodzie Stratagusa (`CYCLES_PER_SECOND` lub odpowiednik) i zapisać. Gdy brakuje
  czasu, pomijać klatki obrazu (`FRAMESKIP=AUTO`).

---

## Źródła

| Co | Skąd | Uwagi |
|---|---|---|
| Silnik Stratagus | `github.com/Wargus/stratagus` | GPL-2.0, C++, skrypty Lua |
| Wargus | `github.com/Wargus/wargus` | skrypty Lua gry i `wartool` (import danych z CD) |
| Port Stratagus 3.3.3 dla AmigaOS 4 | Steffen Häuser, Alinea Computer, kwiecień 2025 | PowerPC jest big endian jak 68k, więc ten port ma już poprawki kolejności bajtów i kod specyficzny dla Amigi. Według zapowiedzi źródła mają trafić do upstreamu, a do tego czasu można je dostać mailem (adres w readme paczki). |
| Stary port AmigaOS 3 + WarpOS (PPC) | Aminet `game/strat/Stratagus.lha`, 2.1 R3 | tylko jako źródło wiedzy. Autor pisze, że na Cyberstorm PPC 330 MHz Wargus był za wolny, żeby grać. |
| Port MorphOS | Aminet `game/strat/Stratagus-morphos.lha`, 2.1 (2005) | tylko jako źródło wiedzy |
| Dane gry | oryginalne CD Warcrafta II w wersji DOS | według starszego README Wargusa wersja Battle.net Edition nie działa. W fazie 0 sprawdzić, co obsługuje obecny `wartool`, także wersja z GOG-a. |

- **`wartool` uruchamiać na PC.** Na Amigę kopiować gotowe, wyciągnięte dane. Nie portować `wartool` na 68k.
- **Nie używać kodu wersji PS1, który wyciekł** (Climax). To kod Blizzarda bez licencji: nie
  ściągać go, nie zaglądać do niego i nie przenosić z niego rozwiązań.
- Zapisać w `docs/PORTING.md`, z którego commitu albo tagu każdego repo zaczynamy.

---

## Architektura (propozycja do potwierdzenia w fazie 0)

**Sposób D, port ze źródeł**, ale tutaj silnik to duży program w C++, jak Zod Engine, VCMI czy
AmiXcom, a nie mała gra w C99:

- Zasady „C99 bez FPU, bez 64 bitów” z planu dotyczą **nowego kodu Amigi** (HAL, sterowniki obrazu
  i dźwięku). Kodu Stratagusa nie przepisujemy, tylko łatamy.
- **Kompilator: bebbo gcc (`m68k-amigaos-gcc`) w Dockerze**, tak jak w UFO. vbcc odpada, bo nie ma C++.
  Flagi: `-m68040` / `-m68060`, zawsze `-mtune=68060`, binarki sprawdzane `WarpBench/find64.sh`.
  Stos przy starcie z ikony: `__stkinit` według planu (faza 3).
- Sprawdzić, jakiego standardu C++ wymaga obecny Stratagus i czy obsługuje go wersja bebbo gcc,
  której używamy. Jeśli nie, do wyboru są łatki albo starszy tag silnika. Decyzję zapisać.
- **Kod upstream bez zmian w katalogu `upstream/`, wszystkie zmiany jako łatki w `patches/`**,
  nakładane przy budowie (procedura „szybki build po zmianie łatek” z UFO).
- **Warstwa platformy:** najpierw sprawdzić, jakiej warstwy (SDL 1.2, SDL2 albo własny HAL) używają
  porty w `C:\Workprojects\AmigaGAMES` (VCMI, AmiXcom, ZOD) i wziąć tę, która działa najlepiej
  na Warpie. Docelowo obraz idzie drogą z fazy 4 planu: składanie w Fast RAM, wysyłanie do VRAM tylko
  zmienionych bloków, przewijanie VRAM→VRAM.
- **Wzorzec na PC:** czysty upstream Stratagus + Wargus zbudowany w MSYS2 UCRT64. Do powtarzalnych
  pomiarów i porównań użyć powtórek (replay) zapisywanych przez Stratagusa. W fazie 0 sprawdzić, czy
  powtórka odtwarza grę deterministycznie także na big endian.

### Układ katalogów

```
upstream/stratagus/     czysty kod silnika (tag zapisany w PORTING.md), nie edytować
upstream/wargus/        czysty kod Wargusa
patches/                łatki na upstream, ponumerowane, każda z opisem
port/amiga/             nowy kod Amigi (HAL, obraz, dźwięk, wejścia, main)
docker/                 obraz z bebbo gcc i zależnościami, build.ps1
tools/                  skrypty (z UFO / Settlers: amiga_remote.py, make_release.py, make_zip.py, …)
winuae/                 konfiguracje i skrypty testów (z UFO, dopasowane)
docs/PORTING.md         stan prac, decyzje, tabela wydajności, znane różnice
releases/, private/     według planu (faza 5)
```

---

## Faza 0 – co zrobić w tym projekcie

1. Sklonować `Wargus/stratagus` i `Wargus/wargus`, zapisać tagi i commity.
2. Z `CMakeLists.txt` spisać zależności (wymagane i opcjonalne) i standard C++. Dla każdej zależności
   podjąć decyzję: budujemy na 68k, zastępujemy albo wyłączamy. Kandydaci do wyłączenia: wideo
   (Theora), MIDI przez FluidSynth (muzyka jako gotowe pliki), sieć w pierwszej wersji.
3. Sprawdzić w upstreamie ślady portów amigowych (`__amigaos4__`, `__MORPHOS__`, `__AROS__`,
   obsługa big endian). Jeśli poprawek z portu OS4 tam nie ma, **powiedzieć użytkownikowi**, że
   trzeba poprosić autora o źródła. Nie pisać maili w imieniu użytkownika.
4. Zbudować wzorzec na PC, wyciągnąć dane `wartool`, sprawdzić kampanię i potyczkę.
5. Przygotować **najcięższą powtarzalną scenę** (wniosek z ZOD): np. potyczka z kilkoma AI na dużej
   mapie, późna faza gry z wieloma jednostkami, zapisana jako powtórka albo zapis gry i uruchamiana
   przełącznikiem. Na PC zmierzyć podział czasu: Lua, AI, szukanie drogi, mgła wojny, minimapa,
   rysowanie, dźwięk.
6. Oszacować koszt na 68060 na podstawie stosunku PC/Warp z poprzednich portów. To tylko szacunek,
   prawdziwy pomiar dopiero na Amidze.
7. Zapisać w `docs/PORTING.md`: tabelę stanu prac, decyzje, ryzyka i plan faz. **Wyjście z fazy 0:**
   akceptacja użytkownika.

---

## Ryzyka (mierzyć, nie zgadywać)

- **Lua:** AI i część logiki działa w skryptach Lua, a interpreter na 060 będzie kosztowny.
  Możliwości: najgorętsze funkcje przenieść do C++, rzadziej wywoływać AI, ograniczyć tworzenie
  obiektów (GC). Każdą zmianę sprawdzać porównaniem powtórki ze wzorcem.
- **Szukanie drogi** przy wielu jednostkach: wnioski z ZOD (zwarte tablice, nie dotykać obiektów
  w spoczynku, siatka przestrzenna z filtrami).
- **Mgła wojny i minimapa** liczone w każdej klatce: liczyć tylko to, co się zmieniło.
- **Rysowanie:** sprawdzić, w jakim formacie pikseli Stratagus składa klatkę. Konwersja 32→8/16
  bitów w każdej klatce byłaby za droga, więc trzeba renderować wprost w formacie ekranu.
- **Pamięć i ładowanie:** rozmiar danych Wargusa w RAM po wczytaniu, czas startu i ładowania mapy.
  Archiwa czytać dużymi blokami, nie szukać nieistniejących plików, pokazywać postęp ładowania.
  Przy wielu małych przydziałach pamięci zastosować własny przydział.
- **Dźwięk:** dużo próbek naraz w bitwie. Decyzja Paula albo AHI po pomiarze.
- **Endianness:** formaty zapisu gry i powtórek, odczyt danych. Zapisy z PC i z Amigi powinny
  być wymienne, a jeśli nie są, zapisać to jako znaną różnicę.

---

## Sterowanie

To gra RTS sterowana myszą. **Standard klawiszy z planu (strzałki, Z, X) tu nie obowiązuje**:
zostają oryginalne skróty Warcrafta II / Stratagusa, a strzałki przewijają mapę. Esc i pauza
działają tak jak w Stratagusie. Gdyby `P` jako pauza kolidowało ze skrótem gry, decyzję podejmuje
użytkownik. F10 (zapis stanu do zgłoszeń) tylko wtedy, gdy nie koliduje ze skrótami gry; w przeciwnym
razie inny klawisz, ustalony z użytkownikiem.

---

## Licencja i wydanie

- Stratagus i Wargus są na GPL-2.0: źródła portu i łatki publiczne, licencje w `doc/` paczki.
- **Dane Blizzarda nigdy w `releases/` ani w gicie.** W paczce `data/ReadMe.txt`: jakie CD jest
  potrzebne i jak na PC wyciągnąć dane `wartool`, a potem skopiować je na Amigę.
- Reszta wydania (szuflada WARP, ZIP, WARP HUB, numer wersji, opisy PL/EN) według fazy 5 planu.
