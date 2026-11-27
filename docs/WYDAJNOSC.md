# AmiWargus – jak zmieniały się czasy (stan na 27.11.2026)

Zestawienie uzysków z portowania: logika gry, rysowanie i wczytywanie. Wszystkie liczby są zmierzone na prawdziwych
Amigach; szczegóły każdego kroku, tryby porównania i pliki wyników są w `docs/PORTING.md`.

- **Amiga 1:** A1200 + Warp 1260 (68060). Pierwsze kroki obrazu i pierwsze pomiary logiki.
- **Amiga 2:** A4000 + Warp 7060 (68060). Wszystko od kroku 4 obrazu.
- Liczby z różnych scen nie są ze sobą porównywalne – każda tabela ma swoją scenę i porównuje „przed” z „po”.
- Każda zmiana ma tryb porównania ze starą drogą (obraz piksel w piksel, skrót stanu gry, wynik wyszukania).

## W skrócie

| Obszar | Na początku | Teraz | Scena |
|---|---|---|---|
| Rysowanie + wysłanie klatki | 493 ms (2 kl./s) | 10–18 ms | początek gry / gra z człowiekiem i 2 AI |
| Przewijanie mapy | 96 ms na klatkę | 9,5–22 ms | gra z człowiekiem / 8 AI nad bazą |
| Tempo gry | zwalniała razem z obrazem | 37,6 z 38 cykli/s | potyczka, z pomijaniem klatek |
| Logika gry w szczycie AI | 437 ms na cykl | 10,8 ms na cykl | 8 AI, ok. 150–165 jednostek |
| Start programu do pierwszej klatki gry | 47,3 s | 15,5 s | potyczka 8 AI z linii poleceń |
| Ekran gry po dwukliku na ikonę | ok. 28 s bez żadnego znaku | okno postępu od razu, ekran po ok. 10 s | start z ikony |

## 1. Rysowanie

### 1.1 Droga obrazu, kroki 0–3 (Amiga 1, początek gry, ms na klatkę)

| Krok | Rysowanie | Wysłanie na kartę | Klatka | Kl./s |
|---|---|---|---|---|
| droga upstreamu (SDL, 32 bity) | 445 | 44 | 493 | 2 |
| paleta i tablice przeliczania SDL liczone raz, nie przed każdym znakiem i jednostką | 119 | 44 | 166 | 6 |
| bez czyszczenia całego ekranu przed klatką | 64–67 | 44,5 | 116 | 8,6 |
| panel co 4. klatkę, na kartę tylko obszar mapy | 45 | 33 | 85 | 11,8 |
| przyrostowe rysowanie mapy: tylko pola, które się zmieniły | 17 | 10 | 34 | 29 |

Największy pojedynczy uzysk: silnik ustawiał paletę przed każdym znakiem tekstu i każdą jednostką, a SDL po każdej
takiej zmianie przebudowywał tablicę 256 kolorów (445 → 119 ms).

### 1.2 Kroki 4–8 (Amiga 2, gra z człowiekiem, ms na klatkę)

| Krok | Widok stoi (człowiek, mgła, 2 AI) | Przewijanie (to samo) | 8 AI, widok stoi, 97 jednostek |
|---|---|---|---|
| krok 3 (32 bity) | 38 | 96 | – |
| 4. ekran 16-bitowy, przewijanie blitterem karty w VRAM | 41 | 30 | – |
| 5. panel rysowany i wysyłany tylko tam, gdzie się zmienił | 31 | 20,5 | 35 |
| 6. mgła liczona tylko dla widoku; stojące jednostki i budynki nie są rysowane | 12 | 16 | 18 |

Dalsze kroki, mierzone w cięższej scenie (walka przy bazie):

| Krok | Walka, mgła, widok stoi | To samo z przewijaniem | 8 AI, widok stoi, 98 jednostek |
|---|---|---|---|
| po pierwszym profilu prawdziwej gry | 17,7 | 12,8 | 21,3 |
| 8. nakładki osobno, tańsza mgła, panel według stanu | 11,4 | 9,5 | 18,1 |
| klatka bez zmian w widoku nie rysuje mapy | 10,4 | – | 17,3 |

Przewijanie: rysowanie samego odsłoniętego paska zamiast całych pól – 16,6 → 14,8 ms (walka z mgłą) i 24,2 → 22,6 ms
(8 AI nad bazą), odstępów ponad 33 ms 84 → 58.

### 1.3 Płynność

| Co | Przed | Po |
|---|---|---|
| przycięcia co sekundę (cykl kolorów, minimapa): odstępy ponad 30 ms, widok stoi | 19 na 500 cykli | 3 |
| to samo przy przewijaniu | 14 | 6 |
| szarpnięcia 170–240 ms w pierwszych sekundach gry | były | usunięte (przygotowanie cyklu kolorów za ekranem wczytywania) |
| linia statusu: resztki starego tekstu | 7 złych przebiegów panelu na 120 | 0 |

### 1.4 Tempo gry (Amiga 2, potyczka)

Wargus przy domyślnej prędkości daje ok. 38 cykli logiki na sekundę. Upstream robi to przy 60 klatkach na sekundę,
czego 68060 nie utrzymuje, więc gra zwalniała razem z obrazem. Teraz jedna klatka przypada na cykl, a gdy brakuje czasu,
pomijany jest obraz, nie logika.

| | Bez pomijania klatek | Z pomijaniem |
|---|---|---|
| cykle gry na sekundę (cel 38) | 36,9 | 37,6 |
| klatki nienarysowane | 0 | 73 z 2399 |
| odstępy ponad 50 ms | 29 | 6 |

Ustawienie prędkości gry: suwak kończy się na 30 (38 cykli/s), domyślnie 25 (34 cykle/s). Usunięte z menu ustawienia,
które wyłączały rysowanie przyrostowe: inne rodzaje mgły (cykl 274 ms i więcej zamiast 30) i podzielony widok (118 ms).

### 1.5 Menu

| Co | Przed | Po |
|---|---|---|
| menu bez zmian na ekranie | cały ekran rysowany i wysyłany co klatkę (ok. 180 ms) | rysowane co 400 ms i od razu po ruchu myszy lub klawiszu |
| muzyka w menu z wieloma przyciskami: przerwy w dźwięku | 350 na 3056 bloków | 32 na 5293 bloki |
| przewijany tekst („Autorzy”) | 2,5 kroku na sekundę | ok. 12 kroków na sekundę, rysowane tylko pole tekstu |
| ekran tytułowy | ok. 48 s (liczony klatkami) | 4 s, kończy go klawisz lub klik |

## 2. Logika gry

### 2.1 Pierwsze pomiary (26.11.2026, scena 8 AI, bez ekranu)

| Zmiana | ms na cykl (cykle 1–300 / 301–600 / 601–900) | Maszyna |
|---|---|---|
| pierwsza działająca wersja, `malloc` z libnix | 93 / 89 / 64 | Amiga 2 |
| własny przydział pamięci (klasy rozmiarów) | 59 / 30 / 9 | Amiga 2 |
| AI: `IsBelongsTo` bez tablicy 2049 liczników przy każdym wywołaniu | 34 / 7,6 / 6,0 | Amiga 1 |

Dłuższa gra (Amiga 1): w 9. minucie gry, przy 147 jednostkach, **437 → 23 ms na cykl** po pierwszej poprawce szukania
punktu zbiórki (AI pytało o wrogów w pobliżu dla każdego odwiedzanego pola mapy).

### 2.2 „Dziwactwa” silnika usunięte 27.11.2026 (Amiga 2, 8 AI, bez rysowania)

Każda z tych zmian daje dokładnie ten sam przebieg gry: skrót stanu gry co 2000 cykli jest identyczny z wersją sprzed
zmiany, a tryb porównania liczy stare i nowe wyszukanie obok siebie (0 różnic).

| Co robił silnik | Przed | Po |
|---|---|---|
| **Szukanie kopalni:** przeszukiwał cały zasięg (dla AI całą mapę), zanim wybrał najlepszą | 21,9 ms na wyszukanie, najdłuższe 72 ms, 134 z 410 ponad 20 ms | 0,74 ms, najdłuższe 2,6 ms, 0 ponad 20 ms |
| **Punkt zbiórki oddziału AI:** 310 z 331 wyszukań nie mogło nic znaleźć, a i tak zalewało całą mapę | 94 ms na wyszukanie, AI 6,9 ms na cykl w szczycie | 4,0 ms, AI 1,4 ms na cykl |
| **Szukanie drogi:** przed każdym wyszukaniem zerował dwie tablice wielkości mapy (ok. 200 KB) | 1,0–1,8 ms na cykl | 0,1–0,4 ms na cykl |

Cała logika w tym samym przebiegu (ms na cykl; budżet przy prędkości 25 to 29,4 ms):

| Cykl gry | Jednostek | Przed trzema poprawkami | Po |
|---|---|---|---|
| 14 000–16 000 | 146 | 17,3 | 9,6 |
| 16 000–18 000 | 165 | 18,2 | 10,8 |
| 20 000–22 000 | 183 | 14,0 | 11,2 |

(W drugim i trzecim wierszu kolumna „przed” jest już po poprawce szukania kopalni – starszego pomiaru dla tych cykli nie ma.)

### 2.3 Ile kosztuje logika w zależności od liczby jednostek

Pomiar sprzed poprawek z punktu 2.2 (8 AI z atakiem morskim, bez rysowania) – pokazuje skalę:

| Jednostek | Logika, ms na cykl | w tym AI |
|---|---|---|
| 76 | 6,3 | 0,6 |
| 156 | 10,3 | 0,8 |
| 226 | 20,5 | 10,2 |
| 313 | 37,6 | 18,4 |

Liczone są wszystkie jednostki na mapie, także niewidoczne. Zwykła gra (człowiek + 7 AI): 7,1 ms przy 132 jednostkach.
Fałszywy trop: skrypty warunków zwycięstwa kosztują 0,22 ms na cykl (1,8 ms tylko w trybie testowym „komputer kontra
komputer”).

### 2.4 Dźwięk

| Co | Koszt |
|---|---|
| efekty przez Paulę (11 025 Hz, 8 bitów) | 0,3–0,5 ms na cykl |
| muzyka (MIDI przeliczone na PC na próbki, odtwarzane jako strumień) | +0,2 ms na cykl |

## 3. Wczytywanie

Amiga 2, potyczka 8 AI startowana z linii poleceń, z dźwiękiem, czas od startu programu:

| Etap | Przed | Po |
|---|---|---|
| skrypty Lua (ekran otwiera się dopiero po nich) | 28,0 s | 6,6 s |
| od otwarcia ekranu do początku wczytywania gry | 4,0 s | 3,9 s |
| mapa | 4,7 s | 4,2 s |
| grafiki jednostek, pocisków, konstrukcji | 8,9 s | 0 s |
| reszta | 1,6 s | 0,7 s |
| **razem do pierwszej klatki gry** | **47,3 s** | **15,5 s** |

Co dało uzysk:

| Zmiana | Uzysk |
|---|---|
| dźwięki czytane przy pierwszym odtworzeniu, nie wszystkie 297 przy starcie | ok. 15 s |
| pliki dźwięków nie są nawet szukane na dysku przy starcie | ok. 7 s |
| grafiki jednostek, pocisków i konstrukcji czytane przy pierwszym użyciu | ok. 9 s |
| dźwięk miksowany w 11 025 Hz zamiast 22 050 Hz (wcześniejszy krok) | wczytywanie z dźwiękiem 124 → 46 s |

Koszt wczytywania przy pierwszym użyciu: krótkie przycięcie, gdy typ jednostki albo dźwięk pojawia się pierwszy raz
(w teście najdłuższa klatka 74 ms, żadna ponad 100 ms; duża bitwa nie była pod tym kątem mierzona).

Start z ikony: okno „AmiWargus – Loading... NN%” od pierwszej sekundy, ekran gry po ok. 10 s, menu główne przed
33. sekundą (poprzednio ok. 80 s, z czego ok. 48 s to ekran tytułowy).

## 4. Co jeszcze zostaje (zmierzone, nieruszone)

| Miejsce | Koszt |
|---|---|
| pętla po jednostkach (każda jednostka co cykl dotyka kilku miejsc w pamięci) | 23% czasu logiki |
| szukanie drogi (sam algorytm) | 12% czasu logiki |
| animacje czytają liczby z tekstu przy każdym kroku | ok. 3,5% czasu logiki |
| szukanie lasu, gdy lasu w zasięgu nie ma | przeszukuje cały zasięg |
| skrypty `guichan.lua`, `ui_pandora.lua`, plik `.sms` mapy | po ok. 2 s przy starcie |
| menu i okna dialogowe | ok. 180 ms na klatkę, gdy coś się w nich zmienia |
| zapis gry | 3–4,5 s |
| wyjście z programu | ponad 25 s |
| pomiar na Amidze 1 po kroku 3 | nie zrobiony |
