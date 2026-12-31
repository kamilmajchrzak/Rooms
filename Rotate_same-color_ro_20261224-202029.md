# Rotate same-color rooms

## User

Make Room rotated by the color - ie, when Player is in a Room, and the Room is a certain color - only the ones colored the same will rotate

## Assistant

Done. Rooms now rotate by color:

- **`Game.cpp`**: `Game::Update()` checks which room the player (mouse) is inside. On left-click while inside a room, it looks up that room's color index and calls `TriggerRotation()` on every room with the same color. Clicking outside any room does nothing.
- **`Room.hpp` / `Room.cpp`**: Added `TriggerRotation()`, `GetColorIndex()`, and `IsRotating()`. Left-click rotation is now driven by `Game` instead of being handled per-room on every click; right-click brick regeneration is preserved.
- **`Player.cpp`**: `GetPosition()` now returns the mouse position, which the room hit-test relies on.

Builds cleanly with `cmake --build cmake-build-debug`.

Note: I based the hit-test on the same grid geometry the rooms are drawn with, so clicks register on the rooms as they appear on screen.

## User

```air-snippet
/Users/kamil/CLionProjects/Rooms/cmake-build-release/Rooms
INFO: Initializing raylib 6.2
INFO: Platform backend: DESKTOP (GLFW)
INFO: Supported raylib modules:
INFO:     > rcore:..... loaded (mandatory)
INFO:     > rlgl:...... loaded (mandatory)
INFO:     > rshapes:... loaded (optional)
INFO:     > rtextures:. loaded (optional)
INFO:     > rtext:..... loaded (optional)
INFO:     > rmodels:... loaded (optional)
INFO:     > raudio:.... loaded (optional)
INFO: DISPLAY: Device initialized successfully 
INFO:     > Display size: 2056 x 1329
INFO:     > Screen size:  1920 x 1080
INFO:     > Render size:  1920 x 1080
INFO:     > Viewport offsets: 0, 0
INFO: GLAD: OpenGL extensions loaded successfully
INFO: GL: Supported extensions count: 43
INFO: GL: OpenGL device information:
INFO:     > Vendor:   Apple
INFO:     > Renderer: Apple M3 Max
INFO:     > Version:  4.1 Metal - 89.4
INFO:     > GLSL:     4.10
INFO: GL: VAO extension detected, VAO functions loaded successfully
INFO: GL: NPOT textures extension detected, full NPOT textures supported
INFO: GL: DXT compressed textures supported
INFO: PLATFORM: DESKTOP (GLFW - Cocoa): Initialized successfully
INFO: TEXTURE: [ID 1] Texture loaded successfully (1x1 | R8G8B8A8 | 1 mipmaps)
INFO: TEXTURE: [ID 1] Default texture loaded successfully
INFO: SHADER: [ID 1] Vertex shader compiled successfully
INFO: SHADER: [ID 2] Fragment shader compiled successfully
INFO: SHADER: [ID 3] Program shader loaded successfully
INFO: SHADER: [ID 3] Default shader loaded successfully
INFO: RLGL: Render batch vertex buffers loaded successfully in RAM (CPU)
INFO: RLGL: Render batch vertex buffers loaded successfully in VRAM (GPU)
INFO: RLGL: Default OpenGL state initialized successfully
INFO: TEXTURE: [ID 2] Texture loaded successfully (128x128 | GRAY_ALPHA | 1 mipmaps)
INFO: FONT: Default font loaded successfully (224 glyphs)
INFO: SYSTEM: Working Directory: /Users/kamil/CLionProjects/Rooms/cmake-build-release
INFO: TIMER: Target time per frame: 16.667 milliseconds
WARNING: WINDOW: SetConfigFlags called after window initialization, Use "SetWindowState" to set flags instead

Process finished with exit code 138 (interrupted by signal 10:SIGBUS)
```

## Assistant

The crash is because `Game` stores `player_` but the constructor never initializes it — `player_->GetPosition()` dereferences garbage memory. Let me fix that.

## Assistant

Fixed. `Game`'s constructor wasn't storing the `Player*` argument, so `player_` was uninitialized and `player_->GetPosition()` crashed with SIGBUS as soon as `Game::Update()` ran. Added `player_(player)` to the initializer list.

Rebuilt both debug and release; the release binary now launches and runs without crashing.

## User

Great!
Now add
- Q and W keys respectively to add/remove rows and columns - it's always the same! Level is A * A only!
- collision between walls of a Rooms and a Player

## Assistant

Now I'll add Q/W level resizing and player-wall collision. Let me update the headers first.

## Assistant

Added both features and verified debug + release build cleanly and launch without crashing.

**Q / W grid resizing**
- `Q` adds a row and column (`density_ + 1`), `W` removes one (`density_ - 1`), always keeping the level a square `A × A`.
- Replaced the old `D`/`F` handlers with `Q`/`W`.
- Added `Game::ResizeLevel()` / `RebuildGrid()` which:
  - recomputes `all_rooms_width_` / `all_rooms_height_` using the actual visual stride (`2 * roomLength + gap`), fixing centering,
  - rebuilds `grid_` positions,
  - resizes `vrooms_` (existing rooms are preserved, new cells get fresh rooms).
- Minimum size is 1×1.

**Player ↔ room wall collision**
- `Player` now stores its resolved position (`SetPosition`/`GetPosition`) instead of reading the mouse directly in `DrawPlayer`.
- `Game::Update()` moves the player toward the mouse in small substeps and resolves collisions after each step, so it can't tunnel through walls and slides along them.
- `cRoom::ResolveCollision()` transforms the player's circle into the room's local brick space (accounting for the room's translation, rotation angle, and 2× scale), tests against every wall brick, and pushes the circle out along the shortest penetration normal. Works correctly with rotated rooms.
- Added helper `Game::GetRoomCenter()` shared by hit-testing and collision.

Note: collision acts on the player circle — the OS cursor still moves freely, but the player circle stops/slides against walls.

## User

Great!
- Whole level has to be in the middle of a window. When Q and W are pressed, take care of the scaling!
- Player CANNOT escape the level. There has to be a boundary around whole level - make it invisible, and it has to have collision as well
- Player spawns in random Room everytime level is randomized by right  mouse click!
- One Room has star in it - if Player Collides - text in the middle says "YOU WON!"

## Assistant

All four features implemented and building cleanly in debug and release.

- **Centered level + scaling** (`Game.cpp`)
  - Grid cells are now stored as offsets relative to the level center, and the whole level is drawn around `world_center_`.
  - `RebuildGrid()` computes `levelScale_ = min(1, fit-to-window)` using the true visual level size; Q/W resizing recomputes the scale, centers, and collision/hit-test geometry so everything stays centered and inside the window.
  - Room hit-testing, wall collision, star collision, and boundary clamping all account for `levelScale_`.

- **Invisible level boundary**
  - `ResolvePlayerCollisions()` clamps the player circle inside the level bounding box (half-size of the full grid minus player radius), applied on spawn and on every movement substep, so the player can never escape the level.

- **Random spawn on right-click**
  - Right-click now resets the win state, re-randomizes room contents (existing behavior), relocates the star, and spawns the player at the center of a random room (excluding the star room so you don't win instantly on spawn).

- **Star + win condition**
  - `cRoom` has `has_star_` with `SetHasStar()` / `HasStar()`, draws a gold 5-pointed star at the room center, and `EnsureStar()` guarantees exactly one star exists (also maintained across Q/W resizing).
  - `Game::IsStarCollision()` tests player-vs-star distance; on collision `won_` is set and a centered **"YOU WON!"** is drawn in the middle of the window.

## User

- Zaraz po wygenerowaniu nowych kolorów, gracz może pojawić się na granicy pokoi (Rooms) co powoduje mały bug. Gracz (Player) musi pojawić się w środku pokoju. Room ma swoją pozycję, ale przesuwam go potem, by 0,0 macierzy było środkiem pokoju! To tam ma pojawić  się gracz!
- Pokoje zmieniają skalę po Q i W. Gracz (Player) też musi!

## Assistant

Rozumiem — naprawiam dwie rzeczy: spawn gracza dokładnie w środku pokoju (bez natychmiastowego "przyciągnięcia" do starej pozycji myszy) oraz skalowanie gracza razem z pokojami.

## Assistant

Poprawione oba punkty:

- **Spawn w środku pokoju** (`Game.cpp`)
  - `SpawnPlayerInRandomRoom()` ustawia gracza dokładnie w `GetRoomCenter()` — czyli w punkcie, w którym po `rlTranslatef`/`rlScalef`/`rlRotatef` znajduje się lokalne `(0,0)` macierzy pokoju (środek pokoju).
  - Dodatkowo kursor (ukryty) jest przestawiany na środek pokoju (`SetMousePosition`) i pomijana jest jedna klatka ruchu (`skipMouseFrame_`), żeby gracz nie został od razu przeciągnięty do starej pozycji myszy / na granicę pokoju zaraz po wylosowaniu nowych kolorów.
  - Przy pierwszym uruchomieniu gracz też startuje w losowym środku pokoju.

- **Skalowanie gracza razem z pokojami** (`Player.hpp/.cpp`, `Game.cpp`)
  - `Player` ma teraz `SetScale()` i rysuje się z promieniem `kRadius * scale_`.
  - `Game::RebuildGrid()` ustawia skalę gracza równą `levelScale_`, więc po `Q`/`W` gracz skaluje się tak samo jak pokoje.
  - Dodany `PlayerRadius()` uwzględnia skalę przy kolizjach ze ścianami, granicą poziomu i gwiazdą, dzięki czemu rozmiar fizyczny gracza jest spójny z rozmiarem wizualnym.

Debug i release budują się czysto, release uruchamia się bez crasha.

## User

- Po wciśnięciu Q lub W gracz też musi mieć losowaną pozycję w samym środku pokoju!

## Assistant

Gotowe. Po wciśnięciu `Q` lub `W` `Game::Update()` teraz:

- resetuje stan wygranej (`won_ = false`),
- zmienia rozmiar poziomu (`ResizeLevel`),
- wywołuje `SpawnPlayerInRandomRoom()` — gracz pojawia się w losowym pokoju, dokładnie w jego środku (z uwzględnieniem skali i przesunięcia macierzy pokoju), zsynchronizowanym kursorem i pominięciem jednej klatki ruchu, żeby od razu nie został przeciągnięty poza środek.

Debug i release zbudowane bez błędów.

## User

Masz pomysł jak stworzyć w takiej grze level łatwy, średni i trudny? Myślałem o algorytmie A* lub Dijkstra (o tych słyszałem).
Generowanie ścieżki lub kilku ścieżek na dany poziom to nie to, bo gracz (Player) może znaleźć inną drogę której nie przewidział generator.
Chciałem generować poziomy z pomocą MLX, oraz rozwiązywać je na bierząco, tak, by podpowiedzieć  graczowi (Player) gdzie ma pójść. To może być bardzo ciężkie dla coraz większych plansz (np 10 na 10 i wzwyż).

## Assistant

Tak — tylko warto od razu oddzielić dwie rzeczy: **generowanie poziomu** i **sprawdzanie/podpowiadanie graczowi**. To, że gracz może znaleźć inną drogę, nie jest problemem, jeśli generator nie sprawdza „jednej zaplanowanej ścieżki”, tylko **istnienie jakiejkolwiek ścieżki w pełnym grafie stanów gry**. Wtedy poziom jest gwarantowanie przechodni, a gracz może iść dowolnie.

## 1. Nie A*/Dijkstra po siatce pokoi, tylko po grafie stanów

W tej grze zwykły graf pokoi nie wystarczy, bo:

- drzwi zależą od obrotu pokoju,
- kliknięcie obraca **wszystkie pokoje tego samego koloru naraz**,
- gracz może obracać tylko kolor pokoju, w którym aktualnie stoi.

Proponowany stan wyszukiwania:

```text
state = (roomIndex, rotColor0, rotColor1, ..., rotColorK)
```

gdzie `rotColorX ∈ {0,1,2,3}` to obrót danego koloru o wielokrotność 90°. Kolorów jest 7, więc maksymalnie:

```text
4^7 = 16384 kombinacji obrotów
```

Dla planszy 10×10 daje to najwyżej:

```text
100 pokoi * 16384 = 1 638 400 stanów
```

To jest spokojnie do policzenia w C++ na M3 Max. Dla mniejszych liczby obecnych kolorów stanów jest znacznie mniej (np. 4 kolory → 100 × 256 = 25 600).

**Akcje w grafie:**
- przejście do sąsiedniego pokoju, jeśli po obu stronach są otwarte drzwi w aktualnych orientacjach (koszt 1),
- obrót grupy kolorów pokoju, w którym stoi gracz (koszt 1),
- cel: pokój z gwiazdą (albo kolizja z gwiazdą).

Ważne: żeby to było tak proste, obrót powinien być stanem **per kolor**, a nie per pokój. W obecnym kodzie każdy `cRoom` ma własny `angle_`; dopóki wszystkie pokoje tego samego koloru obracają się synchronicznie, to wychodzi to samo, ale przy desynchronizacji (np. gdy jeden pokój jeszcze się obraca) stan eksplodowałby do `4^(liczba pokoi)`. Warto zrobić źródło prawdy: `rotation[color]`, a pokoje tylko czytają swój kąt.

## 2. A* czy Dijkstra?

- **A*** — do sprawdzania przechodniości nowego poziomu i do podpowiedzi z aktualnego stanu gracza. Heurystyka: odległość Manhattan w siatce pokoi do pokoju z gwiazdą (jest dopuszczalna, bo każdy ruch zmienia pokój o co najwyżej 1). Przy 1,6 mln stanów i 5 akcjach na stan A* z pamięcią odwiedzonych stanów jest bardzo szybki.
- **Dijkstra** — gdy chcesz mieć odległości do celu dla **wszystkich** stanów naraz (np. żeby podpowiedź była natychmiastowa po każdym ruchu gracza). Można raz na poziom policzyć Dijkstrę „od celu” (w grafie odwróconym, pamiętając że obrót w drugą stronę to 3 kliknięcia) i potem tylko odczytywać dystans dla aktualnego stanu.
- W praktyce do podpowiedzi na bieżąco wystarczy A* liczony **tylko wtedy, gdy zmieni się stan gracza** (pokój lub obroty), a nie w każdej klatce. Ewentualnie cache wyników między ruchami.

Podpowiedź to po prostu pierwsza akcja z optymalnej ścieżki A* od aktualnego stanu gracza — nie trzeba nic generować „z góry”.

## 3. Jak mierzyć trudność poziomu

Po wygenerowaniu poziomu uruchamiasz solver i liczysz metryki:

- minimalna liczba akcji do gwiazdy,
- minimalna liczba wymaganych obrotów,
- liczba różnych kolorów, których trzeba użyć,
- liczba pokoi dostępnych bez użycia obrotów (im więcej, tym łatwiej),
- liczba ślepych zaułków / rozwidleń,
- czy trzeba wykonać obrót, który jednocześnie psuje inną część trasy (efekt uboczny wspólnego koloru),
- stosunek liczby stanów osiągalnych do wszystkich.

Przykładowe progi:

- **Easy**: 0–2 obroty, dużo drzwi, gwiazda blisko, mało kolorów powiązanych, wysoka dostępność pokoi.
- **Medium**: 2–4 obroty, pojawiają się efekty uboczne kolorów, umiarkowana liczba drzwi.
- **Hard**: 5+ obrotów, niska gęstość drzwi, wiele kolorów, konieczne cofanie się / obroty psujące inne przejścia, gwiazda daleko.

Dobry algorytm generowania to **generate → validate → classify → reject/retry**:

1. Losuj pokoje/drzwi/kolory (parametry zależne od wybranego poziomu trudności).
2. Sprawdź solverem, czy gwiazda jest osiągalna z losowego spawnu (wystarczy istnienie ścieżki — gracz może znaleźć inną).
3. Policz metryki trudności.
4. Jeśli nie pasują do wybranego progu — losuj ponownie albo lekko modyfikuj (np. otwórz/zamknij drzwi).
5. Jeśli po X próbach się nie uda — fallback do konstrukcji z gwarancją (np. wylosuj drzewo pokoi, a potem dodaj obroty).

To rozwiązuje Twój problem: nie narzucasz graczowi trasy, tylko weryfikujesz **istnienie dowolnej trasy** w prawdziwym grafie mechaniki.

## 4. A gdzie MLX?

Szczerze: do samego rozwiązywania i podpowiedzi **MLX nie jest potrzebny i może bardziej przeszkadzać** — A*/Dijkstra są deterministyczne, dokładne i szybkie, a MLX w C++ to dodatkowa warstwa/problem z integracją. MLX (Apple ML) ma sens raczej offline:

- generator kandydatów poziomów (sieć generuje układ drzwi/kolorów), ale nadal solver w C++ waliduje przechodniość i trudność,
- klasyfikator trudności na podstawie metryk / rozegranych prób,
- nauczenie heurystyki `h(state)` do przyspieszenia A* na naprawdę dużych planszach,
- uczenie polityki podpowiedzi z danych wygenerowanych przez solver.

Ale dopóki plansze są rzędu 10×10–20×20, czysty solver na grafie stanów jest prostszy, pewniejszy i szybszy niż cokolwiek ML-owego online.

## 5. Uwaga o większych planszach

Przy 10×10 z 7 kolorami ~1,6 mln stanów jest OK. Przy 20×20 i 7 kolorach to ~6,5 mln stanów — nadal do zrobienia w C++ (A* z hashem, kompaktowe klucze `uint32_t`), ale trzeba uważać na pamięć i czas. Wtedy:

- nie licz Dijkstry dla wszystkich stanów, tylko A* on-demand,
- trzymaj stan jako pakowane 2 bity na kolor + indeks pokoju,
- rozważ A* z ważoną heurystyką albo ograniczenie ekspansji,
- podpowiedzi licz tylko na żądanie / gdy gracz zmieni stan,
- ewentualnie podziel planszę hierarchicznie (np. makro-pokoje), jeśli będzie naprawdę ogromna.

Podsumowując: **A* po grafie `(pokój, obroty kolorów)` + generowanie z walidacją i klasyfikacją metryk** to najlepszy kierunek. MLX zostawiłbym jako narzędzie offline do generowania/kategoryzacji, a nie do rozwiązywania w czasie rzeczywistym.

## User

Dobrze, jak generować poziomy łatwe, średnie i trudne, do 10 na 10 max? Potrafisz sporządzić prototyp?
Napisz proste menu gdzie wybieram poziom. Dla konkretnego rozmiaru można wybrać łątwy, średni lub trudny.
Np plansza 5 na 5 może być łatwa, średnia lub trudna.
Klikam przycisk "START" i pojawia się plansza, oraz czasomierz.
Gdy dotknę gwiazdki - wygrywam, czasomierz się zatrzymuje, a mój czas jest zapisany!

## Assistant

Stworzę prototyp: generator poziomów z walidacją solverem (A*/BFS po grafie stanów), menu wyboru rozmiaru i trudności, timer oraz zapis najlepszych czasów. Zacznę od modułu generatora/solvera.

## Assistant

Gotowe — prototyp jest zaimplementowany i zbudowany (debug + release), aplikacja uruchamia się poprawnie.

## Co zostało dodane

### 1. `LevelGenerator.hpp` — generator + walidacja
- **Graf stanów**: `(pokój, obrót każdego użytego koloru)` — dokładnie to, o czym rozmawialiśmy. Kolory są kompresowane do używanych grup, więc stan to `roomCount * 4^grupy`.
- **Solver BFS** (równoważny Dijkstry z jednostkowymi kosztami; można podmienić na A* z heurystyką Manhattan) sprawdza, czy z pokoju startowego **istnieje jakakolwiek ścieżka** do gwiazdy przez drzwi i obroty kolorów. Gracz może iść dowolnie — poziom jest gwarantowanie przechodni.
- **Generowanie**: losowe kolory (2/4/7 w zależności od trudności), drzwi z różnym prawdopodobieństwem i minimalną liczbą, losowy spawn i gwiazda. Kandydat jest akceptowany na podstawie metryk:
  - **Easy**: ≤ 1 obrót, dużo otwartych pokoi,
  - **Medium**: 2–4 obroty, umiarkowana otwartość,
  - **Hard**: ≥ 5 obrotów lub mniej otwartych pokoi.
  - Jeśli żaden kandydat nie przejdzie progu, wybierany jest najlepszy znaleziony; jest też bezpieczny fallback (wszystko otwarte).
- Testowo: generacja 10×10 Hard zajmuje ~1 ms, Medium ~10 ms.

### 2. `Room.hpp/.cpp`
- `Configure(color, doorMask, hasStar)` ustawia pokój z wygenerowanej specyfikacji i zeruje obrót.
- `ResetRotation()`, `GetDoorMask()`.
- Usunięte losowanie z `cRoom::Update()` (teraz poziomem steruje `Game`).

### 3. `Game.hpp/.cpp`
- Konstruktor przyjmuje rozmiar i trudność, generuje zwalidowany poziom.
- `RegenerateLevel()` — używane przez RMB, Q/W i start.
- `SpawnPlayerInRoom()` — gracz zawsze w środku pokoju startowego z generatora.
- Gettery `IsWon()`, `ConsumeTimerReset()`, `GetSize()`, `GetDifficulty()`.

### 4. `main.cpp` — menu, gra, timer, rekordy
- **Menu**: wybór rozmiaru (3×3 … 10×10), trudności (EASY / MEDIUM / HARD), podgląd najlepszego czasu dla wybranej konfiguracji oraz przycisk **START**.
- **Gra**: plansza, HUD z czasem `TIME`, informacją o poziomie i najlepszym czasem.
- **Timer**: startuje po kliknięciu START, resetuje się przy nowym poziomie (RMB / Q / W), zatrzymuje się w momencie dotknięcia gwiazdki.
- **Zapis czasów**: najlepszy czas trafia do pliku `best_times.txt` (w katalogu roboczym) i jest wczytywany przy starcie.
- Po wygranej: `YOU WON!`, czas, oraz `ENTER/SPACE` powrót do menu; `ESC` w trakcie gry wraca do menu.

Sterowanie: LPM w pokoju — obrót koloru, PPM — nowy poziom, Q/W — zmiana rozmiaru, ESC — menu.

## User

Fajnie - ale brak kolorów które były wcześniej! Obecnie są tylko 4. Dodaj te wcześniejsze! :)

## Assistant

Poprawione — wszystkie poziomy (Easy, Medium, Hard) używają teraz pełnej palety 7 kolorów z wcześniejszej wersji: `RED, BLUE, GREEN, YELLOW, ORANGE, PURPLE, WHITE`.

Zmiana w `LevelGenerator.hpp` (`ParamsFor`): `colorCount` ustawiony na `7` dla każdej trudności. Trudność nadal wynika z gęstości drzwi i liczby wymaganych obrotów, a nie z liczby kolorów.

Sprawdziłem też wydajność generowania — nawet 10×10 Medium zajmuje ~35 ms, Hard ~1 ms. Debug i release zbudowane, gra uruchamia się bez błędów.

## User

- Gracz NIE MOŻE urodzić się w Room który nie ma przerw. To jest sytuacja niemożliwa, a więc bez sensu! Popraw to!
- W menu dodaj pole wyboru - sterowanie strzałkami i spacją (dla obrotu pokoi) lub myszką
- podczas gry zabroń generowania poziomu na nowo! taka opcja będzie, ale nie w grze na czas! 
- Dodaj w menu opcje: FREE (można poszerzać level i generować rozstawienie na nowo), TIME ATTACK -> wybór : 60s, 30s, 15s; SPRINT (czyli rekord czasowy)

## Assistant

Gotowe. Wszystkie cztery punkty wdrożone, debug i release zbudowane, gra się uruchamia.

## 1. Spawn tylko w pokoju z otwartym przejściem
Znalazłem główną przyczynę: w `cRoom::RebuildBricks()` flaga `door_` była odwrócona względem renderowania i kolizji — pokój, który solver uważał za otwarty, rysował się jako całkowicie zamurowany. Poprawiłem to (`door_[SIDE] == true` = otwarte przejście, `false` = ściana).

Dodatkowo w `LevelGenerator.hpp` generator wymusza, żeby pokój startowy miał co najmniej jedno otwarcie (`doors != 0`). Test na 960 wygenerowanych poziomach (3×3–10×10, wszystkie trudności): 0 złych spawnów, 0 nieprzechodnich poziomów.

## 2. Wybór sterowania w menu
Nowa sekcja **SELECT CONTROLS**:
- **MOUSE** — gracz podąża za kursorem, LPM obraca kolor pokoju,
- **KEYBOARD (ARROWS + SPACE)** — strzałki poruszają graczem (z kolizjami), SPACJA obraca kolor pokoju, w którym stoi gracz.

## 3. Zakaz regeneracji w grach na czas
`Game::Update()` pozwala na RMB (nowy układ) oraz Q/W (zmiana rozmiaru) **tylko w trybie FREE**. W TIME ATTACK i SPRINT te klawisze są ignorowane — poziom jest stały do końca próby.

## 4. Tryby w menu
Nowa sekcja **SELECT GAME MODE**:
- **FREE** — brak timera, Q/W zmienia rozmiar planszy, PPM generuje nowy układ,
- **TIME ATTACK** — po wybraniu pojawiają się przyciski **60 s / 30 s / 15 s**; odliczanie do zera, przy dotknięciu gwiazdki wygrywasz i pokazuje się czas pozostały, przy przekroczeniu czasu — `TIME'S UP!`,
- **SPRINT** — stoper od 0, zatrzymuje się na gwieździe, najlepszy czas zapisywany w `best_times.txt` i widoczny w menu oraz HUD.

Po zakończeniu (wygrana lub koniec czasu) `ENTER`/`SPACE` wraca do menu, `ESC` działa zawsze. HUD i podpowiedzi na dole dopasowują się do wybranego trybu i sterowania.

## User

- Super! Dodaj jeszcze po przegranej "GAME OVER; Try again?; yes no"
- Zmień sterowanie strzałkami - jedno kliknięcie to przejście do kolejnego pokoju + miła animacja (ale szybka! ma to zająć 10 klatek!)
- Zmień tło w menu. Ma być blada pomarańcza, a w tle, ma być "rzeka" pokoi, które spontanicznie się obracają i "płyną" pod menu w jednym kierunku pod kątem 45 stopni

## Assistant

Wszystko dodane, zbudowane (debug + release) i sprawdzone — gra uruchamia się poprawnie.

## 1. GAME OVER z „Try again?”
Po przegraniu w trybie TIME ATTACK (koniec czasu) pojawia się przyciemnione tło oraz:
- **GAME OVER** (czerwony),
- **Try again?**,
- przyciski **YES** i **NO** (klikalne myszką, kursor jest wtedy pokazywany).

`YES` od razu startuje nową planszę z tymi samymi ustawieniami (rozmiar, trudność, sterowanie, limit czasu) i resetuje timer. `NO` wraca do menu.

## 2. Sterowanie strzałkami — skok między pokojami
W trybie klawiatury jedno naciśnięcie strzałki przenosi gracza do sąsiedniego pokoju, ale tylko jeśli **po obu stronach są otwarte drzwi** (z uwzględnieniem aktualnego obrotu pokoi). Ruch jest animowany przez **dokładnie 10 klatek** z płynnym easingiem (smoothstep). 
- nie można skoczyć przez ścianę ani poza planszę,
- ruch jest blokowany na czas obrotu pokoi,
- SPACJA nadal obraca kolor pokoju, w którym stoi gracz.

## 3. Nowe tło menu
- Tło to **blada pomarańcza** (`RGB 255, 224, 178`).
- W tle płynie **„rzeka” pokoi** w 6 pasmach, pod kątem **45°** (w dół-prawo), z zawijaniem w nieskończoność.
- Pokoje są półprzezroczyste, mają losowe kolory z pełnej palety 7 kolorów, losowe drzwi i **spontanicznie obracają się o 90° lub 180°** z różnym odstępem czasu.
- Delikatna pomarańczowa mgła nakładana na rzekę poprawia czytelność, a napisy i przyciski menu zostały przemalowane na ciemny brąz / ciepłe akcenty, żeby pasowały do nowego tła.

## User

- Super! Popraw jedynie pokoje w menu! Te które "płyną" pod menu faktycznie płyną po przekątnej, ale są  losowo rozmieszczone. Nie chcę tak. Mają być rozmieszczone tak, jak w poziomie, oraz mocno przymazane, zeby się nie wyróżniały względem menu

## Assistant

Poprawione:

- **Pokoje w menu są teraz ułożone w regularną siatkę** — równe rzędy i kolumny, identyczne odstępy i rozmiary, bez losowego rozrzucania i bez jittera. Cała siatka jest obrócona o 45° i płynie po przekątnej w dół-prawo, z bezszwowym zawijaniem.
- **Spontaniczne obroty zostały** — pokoje nadal co jakiś czas obracają się o 90° lub 180°.
- **Tło jest mocno przymazane** — rzeka jest renderowana do tekstury 5× mniejszej (`384×216`) i rozciągana z filtrowaniem bilinearnym, a na wierzch nałożona jest mocna półprzezroczysta warstwa bladego pomarańczu. Dzięki temu siatka jest miękka i ledwo widoczna pod menu, nie konkuruje z napisami.

Debug i release zbudowane bez błędów, gra uruchamia się poprawnie.

## User

- Po wygranej / przegranej dodaj komunikat "try again?"
- Nowa rzecz: Chcę zapisać ten poziom! To co jest wygenerowane, czyli pokoje (kolor i przerwy w ścianach), ich pozycja, pozycja startowa gracza, pozycja gwiazdki - ma być zapisane do prostego małego pliku obok gry "level_<data>.rooms"
- W menu niech będzie opcja "LOAD LEVEL" pod "sprint" "time attack" i "free". Po wejściu, będzie lista, z wyborem poziomu wcześniej zapisanego obok gry. Ważne żeby  gra nie czytała dowolnych plików, a tylko te z rozszerzeniem ".rooms"!

## Assistant

Gotowe — wszystko zaimplementowane, zbudowane (debug i release) i sprawdzone.

## 1. „Try again?” po wygranej i przegranej
Po **wygranej** i po **przegranej** pojawia się teraz wspólny ekran z przyciemnionym tłem:
- `YOU WON!` (złoty) lub `GAME OVER` (czerwony),
- wynik (czas / pozostały czas, jeśli dotyczy),
- **`Try again?`**,
- przyciski **YES** i **NO** (klikalne myszką, kursorjest pokazywany).

`YES` restartuje poziom z tymi samymi ustawieniami i resetuje timer, `NO` wraca do menu.

## 2. Zapisywanie poziomu
W trakcie gry klawisz **S** zapisuje aktualny poziom do pliku obok gry (katalogu programu):
```
level_<RRRR-MM-DD_HH-MM-SS>.rooms
```
Format jest prosty i tekstowy (`LevelFile.hpp`):
```
ROOMS_LEVEL 1
size 5
difficulty 2
spawn <wiersz> <kolumna>
star <wiersz> <kolumna>
rooms 25
room <wiersz> <kolumna> <kolor 0-6> <drzwi 0-15>
...
```
Zapisywane są: rozmiar, trudność, kolor i otwory w ścianach każdego pokoju (w aktualnym obrocie), pozycja każdego pokoju w siatce, pozycja startowa gracza oraz pozycja gwiazdki. Po zapisie na HUD pojawia się komunikat `SAVED: level_...rooms`.

## 3. LOAD LEVEL w menu
- Pod trzema trybami (`FREE`, `TIME ATTACK`, `SPRINT`) jest teraz przycisk **LOAD LEVEL**.
- Po kliknięciu otwiera się lista plików zapisanych obok gry; można przewijać kółkiem myszy, wybrać poziom kliknięciem lub wrócić przyciskiem **BACK**.
- **Czytane są wyłącznie pliki z rozszerzeniem `.rooms`** — zarówno lista, jak i `LoadLevel()` odrzucają wszystko inne. Dodatkowo loader waliduje magiczny nagłówek, wersję, rozmiar, liczbę pokoi, zakresy kolorów/drzwi oraz to, czy pokój startowy ma otwarcie.
- Po wybraniu poziomu gra startuje z zapisaną geometrią, gwiazdą i spawnem, w aktualnie wybranym w menu sterowaniu i trybie gry.

Test round-trip zapisu i odczytu przeszedł poprawnie (w tym odrzucenie pliku z innym rozszerzeniem), a gra uruchamia się bez błędów.

## User

- Zaraz po wybraniu poziomu z "LOAD LEVEL" uruchamia natychmiast ten sam tryb który był wcześniej. Nie chcę tak! Po wybraniu poziomu, gra ma powrócić do menu, z informacją "LOADED: <nazwa>". Wtedy można wybrać warunki, czyli czas, i tryb "time attack" lub inny
- Dodaj opcję drugiego gracza : fabrycznie ma poruszać się na "W, A, S, D" i mieć fioletowy kolor.
- Dodaj "OPTIONS". Tam można zmienić klawisze poruszania się dla konkretnego gracza
- Póki co na planszy jest gwiazdka i jest ona końcem gry! Dodajmy bonusy! :))) Bonus ":)" <uśmiechnięte emoji> : wszystkie pokoje mają przerwy w każdej ścianie, na 3s!; Bonus "X" : wszystkie pokoje mają ten sam kolor (kolor pokoju w którym ten bonus był) a więc po wciśnięciu spacji / prawego przycisku myszki, by obracać pokojami, obracają się wszystkie na całej planszy - bonus trwa 3s; 
- timer bonusów jest wyświetlany pod tym głównym (jeśli główny timer jest na ekranie). Podczas trwania, timer mieni się wszystkimi kolorami, jak tęcza. Z końcem trwania bonusu, gaśnie i znika.

## Assistant

Gotowe — wszystkie cztery punkty działają, a debug i release się budują.

## 1. LOAD LEVEL wraca do menu
- Po wybraniu pliku `.rooms` gra **nie startuje od razu** — wraca do menu z zielonym napisem **`LOADED: <nazwa pliku>`** (obok przycisk `CLEAR`, gdyby chciało się anulować wczytany poziom).
- W menu można wtedy wybrać tryb (`FREE` / `TIME ATTACK` + czas / `SPRINT`), sterowanie oraz drugiego gracza, a dopiero `START` uruchamia wczytany poziom.
- Po starcie wczytany poziom jest zużywany i czyszczony, więc kolejny start bez ponownego wczytania generuje nowy układ.

## 2. Drugi gracz
- W menu jest przełącznik **`2ND PLAYER: OFF/ON`**.
- Domyślnie drugi gracz to **fioletowe kółko**, poruszające się po pokojach klawiszami **W / A / S / D**.
- Gracze startują w tym samym pokoju (fioletowy lekko obok, żeby oba były widoczne).
- Gwiazdkę i bonusy może zebrać dowolny gracz — dotknięcie gwiazdki kończy grę.
- Obsługiwane jest też sterowanie mieszane: `MOUSE` dla P1 + klawiatura dla P2.

## 3. OPTIONS — zmiana klawiszy
- Nowy przycisk **`OPTIONS`** w menu.
- Osobne panele dla **PLAYER 1** i **PLAYER 2** z klawiszami `UP / DOWN / LEFT / RIGHT`.
- Kliknięcie przycisku klawisza i naciśnięcie nowego klawisza zmienia przypisanie; `ESC` anuluje przechwytywanie lub wraca do menu.
- Ustawienia klawiszy są używane w grze, a HUD pokazuje aktualne klawisze graczy.

## 4. Bonusy
- W każdym poziomie losowane są dwa bonusy (inne niż spawn i gwiazdka), zapisywane też w plikach `.rooms` (format v2, starsze v1 nadal się wczytują):
  - **`:)`** — na 3 s wszystkie pokoje mają otwarte przejścia we wszystkich ścianach.
  - **`X`** — na 3 s wszystkie pokoje przyjmują kolor pokoju, w którym był bonus; wtedy obrót obraca wszystkie pokoje na planszy. Po 3 s kolory wracają do pierwotnych.
- Timery aktywnych bonusów wyświetlają się pod głównym timerem (w `SPRINT` i `TIME ATTACK`), mienią się kolorami tęczy i znikają po wygaśnięciu.

Buildy `cmake-build-debug` i `cmake-build-release` przechodzą, release uruchamia się poprawnie, a test zapisu/odczytu `.rooms` v2 przeszedł.

## User

- W opcjach, gracze muszą móc wybrać sobie kolor spośród tych, które używają  pokoje!
- Póki co, jest tylko spacja dla obojga. Niech każdy gracz ma swój przycisk do obracania pokoi! 
- Bonusy obracają się razem z pokojami - nie chcę tak! Zmień to

## Assistant

Gotowe — wszystkie trzy zmiany wdrożone i zbudowane (debug + release).

## 1. Wybór koloru graczy w OPTIONS
- W panelach `PLAYER 1` i `PLAYER 2` doszła sekcja **`COLOR`** z 7 próbkami kolorów.
- Są to dokładnie te same kolory, których używają pokoje: **czerwony, niebieski, zielony, żółty, pomarańczowy, fioletowy, biały**.
- Wybrany kolor od razu zmienia kolor gracza (domyślnie P1 = biały, P2 = fioletowy).

## 2. Osobny klawisz obracania dla każdego gracza
- `KeyBindings` ma teraz osobne pole `rotate`.
- Domyślnie:
  - **P1** — strzałki + **SPACE** (w trybie myszy nadal też LMB),
  - **P2** — **W/A/S/D** + **E**.
- W `OPTIONS` każdy gracz ma teraz wiersz **`ROTATE`**, więc można przypisać własny klawisz obracania niezależnie od drugiego gracza.
- HUD pokazuje aktualne klawisze ruchu i obrotu obu graczy.

## 3. Bonusy nie obracają się z pokojami
- Ikony bonusów `:)` oraz `X` są rysowane w środku pokoju **bez transformacji obrotu pokoju**, więc pozostają cały czas pionowo i nie wirują podczas obracania pokoju.

## User

- Ten gracz który   jako pierwszy dotarł do gwiazdki musi być zwycięzcą. Trzeba zmienić "YOU WON" gdy jest dwóch graczy w grze. W przypadku wygranej, "Player 1 WON" lub "Player 2 WON"
- Gdy dwóch graczy jest w jednym pokoju, to widać ich obok siebie - i dobrze! Ale gdy gracz opuszcza taki pokój, to  może być w samym środku. Niech pozycje graczy są dzielone po równo tylko wtedy, gdy oboje są w jednym pokoju

## Assistant

Gotowe — obie rzeczy poprawione, debug i release zbudowane, release uruchamia się poprawnie.

## 1. Zwycięzca przy dwóch graczach
- `Game` zapamiętuje teraz, który gracz pierwszy dotknął gwiazdki (`GetWinner()`).
- Przy jednym graczu nadal pokazuje się `YOU WON!`.
- Przy dwóch graczach na ekranie wygranej pojawia się:
  - **`PLAYER 1 WON!`** albo
  - **`PLAYER 2 WON!`**
- W przypadku dotknięcia gwiazdki w tym samym momencie pierwszeństwo ma Player 1.

## 2. Pozycje graczy tylko przy wspólnym pokoju
- Gdy obaj gracze są w tym samym pokoju, stoją obok siebie **symetrycznie po obu stronach środka** pokoju.
- Gdy któryś gracz opuszcza pokój:
  - pozostający gracz wraca na środek swojego pokoju,
  - odchodzący gracz ląduje na środku nowego pokoju (chyba że trafia do pokoju z drugim graczem — wtedy znów ustawiają się obok siebie).
- W trybie myszy P1 nadal porusza się swobodnie, a P2 jest wyśrodkowany, gdy jest sam w pokoju.

## User

- Dodajmy "twin start" on/off : on - oboje graczy startują  z tego samego pokoju; off - gracze mają wylosowane pozycje
- Nowa opcja rozgrywki : "Minotaur" - po planszy porusza się emoji diabła. Jeśli gracz go dotknie - umiera i GAME OVER. Tym samym, żywy gracz wygrywa. Minotaur porusza się od pokoju do pokoju, ale ruchem jednostajnym, i powolnym. Losuje gdzie pójść. Jego ruchy nie są przemyślane. Losuje gdzie pójść, i przesuwa się do innego pokoju. Można wybrać liczbę minotaurów na planszy w menu.

## Assistant

Gotowe — `twin start` oraz tryb z Minotaurami są dodane, a debug i release się budują. Release uruchamia się poprawnie.

## 1. TWIN START: ON / OFF
- W menu doszedł przełącznik **`TWIN START: ON/OFF`** (domyślnie `ON`).
- **ON** — obaj gracze startują w tym samym pokoju (jeśli drugi gracz jest włączony).
- **OFF** — Player 1 startuje w pokoju startowym poziomu, a Player 2 dostaje losowy inny pokój (z pominięciem gwiazdki i pokoju P1, z preferencją pokoi z przejściem).
- Ustawienie działa też dla wczytanych poziomów i jest zachowywane przy `Try again?`.

## 2. MINOTAURY
- W menu jest wybór liczby minotaurów **`MINOTAURS: - N +`** (od 0 do 5, domyślnie 0).
- Minotaur jest rysowany jako stylizowana twarz diabła z rogami.
- Porusza się **losowo między sąsiednimi pokojami**, **ruchem jednostajnym i powolnym** (ok. 2,8 s na pokój), bez planowania trasy i bez sprawdzania ścian.
- Minotaury startują z dala od graczy i gwiazdki.
- Kolizja z graczem:
  - **1 gracz** — gracz ginie, pojawia się `GAME OVER`.
  - **2 graczy** — trafiony gracz ginie, a drugi, żywy gracz natychmiast wygrywa (`PLAYER 1 WON!` / `PLAYER 2 WON!`). Jeśli obaj zginą w tym samym momencie — `GAME OVER`.
- Martwy gracz znika z planszy, a timer w trybach timed zatrzymuje się poprawnie przy przegranej.

## User

Minotaury przechodzą przez ściany. Nie moga!  Dotyczą ich te same zasady co graczy! Popraw to! :)

## Assistant

Poprawione — minotaury nie przechodzą już przez ściany.

- Minotaur może wybrać tylko taki sąsiedni pokój, do którego prowadzi **otwarte przejście w obu pokojach** (z uwzględnieniem aktualnego obrotu pokoi) — dokładnie na tej samej zasadzie co ruch gracza.
- Minotaur nie zaczyna ruchu, gdy któryś z pokoi się aktualnie obraca — tak jak gracze.
- Jeśli nie ma żadnego otwartego przejścia, minotaur czeka w pokoju i co jakiś czas ponawia losowanie; gdy pokoje zostaną obrócone albo zadziała bonus `:)`, może wtedy wyruszyć.
- Bonus `:)` nadal otwiera mu wszystkie ściany, tak samo jak graczom.

Debug i release zbudowane, release uruchamia się poprawnie.

## User

- Minotaurom nie wolno kraść bonusu
- Minotaury nadal przechodzą przez ściany :( Czy poŻoj po obrocie zmienia swój stan ogólny? Czy Minotaur ma jak sprawdzić jaki jest obecny stan pokoju (bo chyba kieruje się tym jaki był, i  dlatego przechodzi przez ściany)

## Assistant

Poprawione — miałeś rację co do przyczyny.

## Dlaczego minotaur przechodził przez ściany
Pokój po obrocie faktycznie zmienia stan: `GetRotationSteps()` rośnie, a aktualne przejścia trzeba liczyć z `RotateMask(GetDoorMask(), GetRotationSteps())`. Minotaur sprawdzał przejście **tylko raz, w momencie wyboru celu**, a potem szedł do niego przez ~2,8 s. Jeśli w tym czasie:
- gracz obrócił pokoje i ściana się zamknęła, albo
- wygasł bonus `:)` i ściany wróciły,

minotaur dalej szedł wybraną wcześniej trasą — czyli przechodził przez już zamkniętą ścianę.

## Co zostało zmienione
- Minotaur sprawdza teraz **aktualny stan przejścia w każdym frame** ruchu.
- Jeśli w trakcie wędrówki ściana się zamknie lub pokój zacznie się obracać, minotaur **przerywa ruch i zostaje w pokoju źródłowym**.
- Wybór kolejnego pokoju odbywa się wyłącznie przez aktualnie otwarte, pasujące przejścia w obu pokojach (albo przez wszystkie ściany podczas aktywnego bonusu `:)`).
- Minotaury nie biorą udziału w zbieraniu bonusów — bonusy mogą zbierać wyłącznie **żywi gracze**; minotaur przechodzący przez pokój z bonusem nie zabiera go.

Debug i release zbudowane, release uruchamia się poprawnie.

## User

Ok. Dodajmy tryb online! Mam tu WebSockets zainstalowane przez homebrew. Nie wiem czy TCP IP będzie lepsze czy UDP.

## Assistant

Gotowe — dodałem tryb online oparty o **TCP/IP** (natywne sockety, bez dodatkowych bibliotek).

## Dlaczego TCP, a nie UDP / WebSockets?
- **TCP lepszy niż UDP** dla tej gry: ruch jest mały, a ważne jest, żeby obroty pokoi, pozycje i stan gry dotarły w całości i w kolejności. UDP wymagałby własnej obsługi retransmisji i kolejności.
- **WebSockets odpadają jako zbędny narzut** (handshake HTTP + ramkowanie), a zainstalowany `websocketpp 0.8.2` nie kompiluje się z obecnym `asio 1.38`.
- Model jest **host-authoritative**: host liczy całą grę i wysyła snapshoty, gość wysyła tylko akcje (ruch/obrót).

## Co zostało dodane
- Nowy przycisk **PLAY ONLINE** w menu.
- Ekran online:
  - **HOST GAME** — nasłuchuje na porcie **7777** i pokazuje lokalne IP,
  - pole adresu + **JOIN GAME** — domyślnie `127.0.0.1`; na LAN wpisz IP hosta (Backspace edytuje adres),
  - obsługa błędów połączenia i rozłączenia.
- Host kontroluje **PLAYER 1** (zgodnie z wybranymi ustawieniami), gość kontroluje **PLAYER 2** klawiszami P2 z OPTIONS (domyślnie `W/A/S/D` + `E`).
- Synchronizowany jest cały stan: pokoje, kolory, drzwi, obroty, bonusy, gracze, minotaury, tryb, czas, zwycięzca/porażka.
- Klient widzi animacje obrotów i płynne pozycje graczy/minotaurów ze snapshotów.
- Po zakończeniu rundy host może kliknąć **YES**, co restartuje grę również u gościa; gość widzi „Waiting for host…”.
- Po rozłączeniu gra wraca do ekranu online z komunikatem błędu.

## Testy
- Test sieciowy TCP + serializacji snapshotów: `net_test OK`.
- Debug i Release zbudowane poprawnie.
- Release uruchamia się poprawnie.

Na tym samym komputerze wystarczy uruchomić dwie instancje gry: w jednej **HOST GAME**, w drugiej **JOIN GAME** z `127.0.0.1`. Na LAN gość wpisuje IP wyświetlone u hosta i oba komputery muszą mieć dostępny port **7777**.

## User

- Bonusy mogą być opcjonalne. W menu niech będzie checkbox czy je chcemy czy nie "BONUSES : [ X ]"
- Gracza ledwo widać. Niech będzie nieco większy, i niech będzie za nim smuga, gdy się rusza.

## Assistant

Dodałem obie rzeczy:

## 1. Opcjonalne bonusy
- W menu obok `TWIN START` i `MINOTAURS` jest teraz przycisk/checkbox:
  - `BONUSES : [ X ]` — bonusy włączone (domyślnie),
  - `BONUSES : [   ]` — bonusy wyłączone.
- Po wyłączeniu:
  - na planszy nie pojawiają się pokoje z `:)` ani `X`,
  - nie da się ich zebrać ani aktywować efektów bonusów,
  - zapis poziomu nie zapisuje ukrytych bonusów,
  - w trybie online ustawienie hosta obowiązuje w całej sesji.

## 2. Większy gracz i smuga
- Powiększyłem promień gracza z `10` do `14` i dodałem ciemną obwódkę, żeby lepiej odcinał się od tła i pokoi.
- Gracz zostawia teraz za sobą **zanikającą smugę** w swoim kolorze, która pojawia się tylko podczas ruchu.
- Smuga jest czyszczona przy respawnie, zmianie poziomu/rundy i teleporcie, żeby nie rysowała się przez całą planszę.

Debug i release zbudowane, release uruchamia się poprawnie.

## User

- Po "Play again" generuj nowy poziom, bo wciąż jest ten sam.
- Dodaj opcję fullscreen, a w Options, listę popularnych rozdzielczości (tych które oferuje GPU?)
- Smuga za graczej wygląda słabo. Potraktuj go jak pędzel (jak dla programu typu Paint), a ślad / smuga za nim ma znikać dość szybko. Po prostu obecna metoda robienia smugi wygląda nieciekawie.

## Assistant

Zrobione:

- **Play again / Try again** generuje teraz nowy, losowy poziom z zachowaniem rozmiaru, trudności, trybu, liczby graczy, minotaurów i ustawienia bonusów (również u hosta online — gość dostaje nową planszę).
- **Fullscreen + rozdzielczości**:
  - w `OPTIONS` doszła sekcja `DISPLAY` z przyciskiem `FULLSCREEN: ON/OFF`,
  - obok lista popularnych rozdzielczości do wyboru w trybie okienkowym (`1280x720` … `3840x2160`),
  - cała gra jest renderowana w wirtualnym `1920x1080` i skalowana z zachowaniem proporcji, więc działa zarówno w pełnym ekranie, jak i po zmianie rozmiaru okna,
  - kursor i pozycja myszy są poprawnie mapowane na współrzędne wirtualne.
- **Smuga gracza**:
  - zamiast nakładających się kółek jest teraz jedna gładka wstęga ciągnięta za graczem jak pędzel,
  - ma szerokość pędzla, płynnie zanika od gracza do ogona i znika szybko (~0,22 s),
  - jest czyszczona przy respawnie, zmianie rundy/poziomu i teleporcie, działa też u klienta online.

Debug i release zbudowane, smoke test release przeszedł poprawnie.

## User

Nie mogę zmienić rozdzielczość, gdy jestem w trybie FULLSCREEN. Nie mogę wyjść z gry za pomocą ESC. Popraw proszę! :)

## Assistant

Poprawione:

- **ESC** — na głównym menu zamyka teraz grę. W grze, opcjach i online ESC nadal cofa o jeden ekran (np. z rozgrywki do menu), a kolejne ESC w menu wychodzi z gry.
- **Rozdzielczość w FULLSCREEN** — przyciski rozdzielczości działają teraz również w pełnym ekranie. Wybrana rozdzielczość zmienia rozdzielczość renderowania gry (render target), a obraz jest skalowany do pełnego ekranu z zachowaniem proporcji. W trybie okienkowym nadal zmienia rozmiar okna.

Debug i release zbudowane, smoke test release przeszedł poprawnie.

## User

Dodajmy w menu opcję z ilu kolorów ma być generowana plansza pokoi. Od 1, do wszystkich możliwych.

## Assistant

Dodane:

- W menu głównym jest teraz selektor **`COLORS:`** z przyciskami `-` / `+` pozwalający wybrać od **1 do 7** kolorów używanych do generowania planszy.
- Generator losuje kolory z wybranego zakresu (przy mniejszej liczbie wszystkie wybrane kolory nadal pojawiają się na planszy).
- Ustawienie jest przekazywane do gry lokalnej i hosta online oraz zapamiętywane przy **Try again**, odświeżaniu planszy w FREE (RMB) i zmianie rozmiaru.
- Wczytane pliki `.rooms` zachowują własne kolory.

Debug i release zbudowane, smoke test przeszedł poprawnie.

## User

- Gracz jest zbyt blisko gwiazdki (końca gry). Bez względu na poziom trudności. Losuj ich pozycje po przekątnej. Np gracz jest w górnym lewym rogu, więc gwiazdka w  prawym dolnym etc. Mają być możliwie najdalej od siebie.
- opcja "Twin start" ma wyświetlać się tylko wtedy, gdy wybieram że chcę grać w 2 osoby.

## Assistant

Zrobione:

- **Gracz i gwiazdka na przekątnej** — generator zawsze umieszcza ich w przeciwległych narożnikach planszy (np. lewy górny ↔ prawy dolny lub prawy górny ↔ lewy dolny), czyli w pozycjach maksymalnie oddalonych od siebie. Dotyczy to wszystkich rozmiarów i poziomów trudności, także planszy awaryjnej. Losowany jest zarówno wybór przekątnej, jak i to, w którym narożniku startuje gracz.
- **`TWIN START` tylko dla 2 graczy** — przycisk pojawia się dopiero po włączeniu `2ND PLAYER: ON`. Gdy grasz sam, opcja jest ukryta, a pozostałe elementy wiersza (`BONUSES`, `MINOTAURS`, `COLORS`) są wyśrodkowane.

Debug i release zbudowane, test generatora (poprawna przekątna i liczba kolorów) oraz smoke test przeszły poprawnie.

## User

Gra jest super! Terazgdy koniec poziomu jest daleko, to gra się w nią świetnie! Możesz mi wytłumaczyć jak zaprojektowałeś poziomy tj łatwy, średni i trudny? Nic już nie zmieniaj :)

## Assistant

Jasne — poziomy nie są „ręcznie rysowane”, tylko generowane proceduralnie i oceniane przez solver. Cały mechanizm siedzi w `LevelGenerator.hpp`.

## 1. Losowanie planszy

Dla wybranego rozmiaru `N×N` generator losuje:

- **kolory pokoi** — z wybranej puli `1..7`, w miarę równomiernie (każdy wybrany kolor jest używany),
- **drzwi w każdym pokoju** — każda ze ścian N/E/S/W jest otwierana z pewnym prawdopodobieństwem, z gwarancją minimalnej liczby drzwi,
- **pozycję gracza i gwiazdki** — teraz zawsze w przeciwległych narożnikach, czyli maksymalnie daleko od siebie.

Każdy pokój ma kolor, a obrót obraca **wszystkie pokoje tego samego koloru**. To sprawia, że plansza jest zagadką zależną od kolorów, a nie tylko labiryntem.

## 2. Solver sprawdza, czy da się wygrać

Po wylosowaniu planszy uruchamiany jest BFS po stanach:

- pozycja gracza (który pokój),
- obrót każdej grupy kolorów (`0..3`),

a akcjami są:

- przejście przez otwarte, zgodne drzwi,
- obrót koloru pokoju, w którym aktualnie stoi gracz.

Solver liczy m.in.:

- **`rotations`** — ile obrotów jest na najkrótszej ścieżce do gwiazdki,
- **`openRooms`** — ile pokoi gracz może zwiedzić **bez żadnego obrotu** od startu,
- **`openFraction`** = `openRooms / wszystkiePokoje`.

Plansza jest odrzucana, jeśli w ogóle nie da się dojść do gwiazdki.

## 3. Trzy poziomy trudności

Parametry różnią się gęstością drzwi i liczbą prób:

| Poziom | Szansa na drzwi | Min. drzwi w pokoju | Maks. prób |
|---|---:|---:|---:|
| **EASY** | 75% | 2 | 120 |
| **MEDIUM** | 55% | 1 | 220 |
| **HARD** | 42% | 1 | 320 |

Dodatkowo każdy poziom ma własne kryteria akceptacji:

### EASY
- najwyżej **1 obrót** na najkrótszej ścieżce,
- co najmniej **45% planszy** dostępne od razu bez obrotów.

Czyli dużo otwartych drzwi, mało kombinowania, gracz szybko widzi drogę.

### MEDIUM
- od **2 do 4 obrotów** na najkrótszej ścieżce,
- co najmniej **20% planszy** dostępne bez obrotów.

Trzeba już sensownie pokombinować kolorami, ale plansza nie jest jeszcze bardzo ciasna.

### HARD
Akceptowane są plansze, które spełniają przynajmniej jeden warunek:

- co najmniej **5 obrotów**, albo
- co najmniej **4 obroty** i nie więcej niż **50%** planszy otwarte od razu, albo
- co najmniej **3 obroty** i nie więcej niż **30%** planszy otwarte od razu.

Czyli mniej drzwi, więcej blokad i konieczność wielokrotnego obracania kolorami.

## 4. Wybór „najlepszej” nieudanej próby

Jeśli w limicie prób żadna plansza nie spełni idealnych kryteriów, generator nie poddaje się od razu — zapamiętuje najlepszą napotkaną planszę według funkcji punktacji:

- **EASY** preferuje mało obrotów i dużo otwartych pokoi,
- **MEDIUM** preferuje wynik blisko **3 obrotów** i **50% otwartej planszy**,
- **HARD** preferuje dużo obrotów (do 9) i mało otwartych pokoi.

Dopiero gdy nawet żadna plansza nie była rozwiązywalna, używany jest awaryjny fallback: wszystkie pokoje otwarte, gracz w jednym rogu, gwiazdka w przeciwnym. Dzięki temu gra nigdy nie dostanie nieskończonej pętli ani nierozwiązywalnego poziomu.

Krótko mówiąc: **łatwy = otwarty i prosty, średni = kilka obrotów, trudny = ciasny labirynt z wieloma obrotami**, a każda wygenerowana plansza jest wcześniej sprawdzona solverem.
