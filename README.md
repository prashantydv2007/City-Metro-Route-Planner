# City Metro Route Planner (`MetroGraph`)

A complete, multi-platform **Delhi Metro & NCR Route Planning System** built in **C11** and **HTML5 / CSS3 / Vanilla JavaScript**, modeling **262 stations**, **279 bidirectional track connections**, and **11 metro lines** as an adjacency list graph with **Breadth-First Search (BFS)** and **State-Space Dijkstra** pathfinding.

> **Live Web App:** **[Launch MetroGraph Web App](https://prashantydv2007.github.io/City-Metro-Route-Planner/webapp/index.html)** (`https://prashantydv2007.github.io/City-Metro-Route-Planner/webapp/index.html`)

---

## Project Screenshots

### 1. Interactive Web App — Route Finder, Live DSA Telemetry & Fork Alerts
*Computes step-by-step journeys (`Kashmere Gate -> Noida City Centre`), interchange points (`Mandi House`), train signboard headings, live State-Space Dijkstra / BFS telemetry, and proactive `FORK ALERT` warnings at track splits like `Yamuna Bank`.*

![MetroGraph Web App Route Finder and Fork Alert](screenshots/web_route_finder_fork.png)

### 2. Native Windows Desktop GUI (`Win32 API + GDI+`) — Fewest Stops (`BFS`)
*Pure C desktop application featuring station search, mode switching, DMRC fare metrics, and turn-by-turn itinerary.*

![MetroGraph Win32 Desktop GUI](screenshots/gui_route_finder.png)

### 3. All 11 Metro Lines Explorer & Interactive HD Vector Map
*Browse all `262` stations grouped across `11` lines and pan/zoom the zero-blur Delhi Metro map (`1200%` SVG zoom in Web App, `10x` GDI+ zoom on Desktop GUI).*

| Metro Lines Explorer (`11 Lines`) | HD Interactive Delhi Metro Map |
| :---: | :---: |
| ![All 11 Metro Lines Explorer](screenshots/metro_lines.png) | ![Interactive HD Metro Map](screenshots/hd_metro_map.png) |

### 4. Live Graph Adjacency List Inspector
*Inspect every vertex (`struct Station`) and its outgoing track edges (`line`, `neighbor`, `distance km`, `time min`) directly in memory.*

![Live Graph Adjacency List Inspector](screenshots/graph_edges.png)

---

## Technologies, Data Structures & Algorithms Used

### Technology Stack
* **Core Engine & CLI (`graph.h`, `graph.c`, `main.c`):** Pure **C11** compiled with GCC (`-Wall -Wextra -std=c11`), zero external runtime dependencies.
* **Native Desktop GUI (`main_gui.c`):** Pure C **Windows Win32 API** and **GDI+** (`-mwindows -lgdiplus -lshell32`) for double-buffered custom UI and hardware-smooth HD map pan/zoom.
* **Web Application (`webapp/`):** **HTML5, CSS3, Vanilla ES6 JavaScript**, bundled JSON graph data (`metro_data.js`), and scalable **Vector SVG** (`delhi_metro_map.svg`) — runs 100% client-side with zero frameworks or backend servers.

### Data Structures Implemented
1. **Adjacency List Graph (`struct Graph`, `struct Station`, `struct Node`):**
   * Stores `262` vertices and `279` undirected edges (`558` directed adjacency nodes) in `O(V + E)` space — saving ~96% memory compared to an `O(V^2)` adjacency matrix (`262 x 262 = 68,644` sparse entries).
   * Each edge node stores target `dest`, `line` name, `distance` (km), and `time` (minutes).
2. **FIFO Queue (`struct Queue`):** Level-by-level frontier traversal during Breadth-First Search.
3. **LIFO Stack (`struct Stack`):** Reverses predecessor pointers (`parent[]` / `prevState[]`) cleanly from destination back to origin for sequential itinerary output.
4. **2D Composite State Array (`distCost[station * 13 + line]`):** Tracks minimum travel cost independently for each `(station, active_line)` state during Minimum-Transfer optimization.

### Algorithms Implemented
1. **Breadth-First Search (`BFS`) — Fewest Stops Mode:**
   * Explores unweighted station hops level-by-level in `O(V + E)` time to guarantee the minimum possible station count between any two stations.
2. **State-Space Dijkstra — Minimum Transfers Mode:**
   * Evaluates `(station, line)` pairs with transition cost `1` per track hop plus a `+1000` virtual penalty whenever switching metro lines (`uLine != eLine`), trading extra stops when needed to eliminate unnecessary physical line transfers.
3. **Forward Terminus Tracing (`findTerminalStation`):**
   * Walks forward along the active line edge chain from `from -> to` until hitting the line terminus or loop end, outputting the exact front train LED heading (e.g., `Towards Noida Electronic City`).
4. **Line-Degree Fork Detection (`getLineDegree`):**
   * Counts outgoing edges matching the active metro line at each boarding station. Whenever `degree >= 3`, flags a **track bifurcation fork** before boarding.

---

## Key Features

* **Dual Optimization Modes:** Toggle instantly between **Fewest Stops (BFS)** and **Minimum Transfers (State-Space Dijkstra)**.
* **Official DMRC Distance-Based Fare Calculator (`calculateFare`):**
  * `0 – 2.0 km` : **Rs 10**
  * `2.0 – 5.0 km` : **Rs 20**
  * `5.0 – 12.0 km` : **Rs 30**
  * `12.0 – 21.0 km` : **Rs 40**
  * `21.0 – 32.0 km` : **Rs 50**
  * `> 32.0 km` : **Rs 60**
* **Proactive Track Fork Alerts (`degree >= 3`):** Alerts passengers at **Yamuna Bank** (Blue Line split), **Ashok Park Main** (Green Line split), **Dhaula Kuan** (Orange/Airport branch), and **DLF Phase 2** (Rapid Metro loop) so commuters verify the train's front LED signboard before boarding.
* **Train Direction Guidance:** Displays clear `Board train: Towards <Terminus>` instructions on every single hop, plus `[Interchange: Line A -> Line B]` tags whenever transferring.
* **11-Line Network Explorer (`262` Stations):** Filter all lines, inspect stops sequentially, and assign any station directly as **From** or **To**.
* **Zero-Blur Interactive HD Metro Map:** Scroll-wheel and double-click zoom (`1200%` SVG vector zoom in Web App; `10x` smooth GDI+ zoom on Desktop), click-and-drag pan, and full-screen view.
* **Live Graph Edge & Telemetry Inspector:** Inspect every adjacency list node and view real-time algorithm metrics (states/vertices visited, edges scanned, stack size, execution time in `ms`).

---

## How It Works (Step-by-Step Pipeline)

1. **Graph Construction:** On startup, `loadDataFromFile()` (C) or `new MetroGraph(METRO_DATA)` (JS) ingests `262` stations and `279` bidirectional edges from `metro_data.txt` into linked adjacency lists in memory (and caches `metro_data.bin` in CLI mode).
2. **Route Search Dispatch:**
   * If **Fewest Stops** is selected, BFS expands vertices in FIFO order until reaching `dest`.
   * If **Minimum Transfers** is selected, State-Space Dijkstra explores `(station, line)` states minimizing `interchanges * 1000 + stops`.
3. **Path Reconstruction:** A LIFO Stack unwinds parent pointers from destination back to origin in forward boarding sequence.
4. **Metrics & Safety Evaluation:** Sums exact segment `distance` and `time`, maps total kilometers to DMRC fare slabs, detects line changes, traces line terminuses via `findTerminalStation()`, and runs `getLineDegree()` to inject `FORK ALERT` advisories wherever a track branches.
5. **Cross-Platform Rendering:** Displays identical computed metrics across the interactive **Web App**, native **Win32 Desktop GUI**, and **Terminal CLI**.

---

## How It Differs From (and Improves Upon) the Official Delhi Metro App

| Capability | Standard Official Metro App | City Metro Route Planner (`MetroGraph`) |
| :--- | :--- | :--- |
| **Algorithmic Transparency** | Black-box server response; hides why a route was selected | **Glass-box DSA engine** showing exact BFS vs State-Space Dijkstra telemetry, visited vertices/states, and edge relaxations |
| **Routing Control** | Often gives one default path with minimal explanation | Instant side-by-side control over **Fewest Stops (`BFS`)** vs **Minimum Transfers (`+1000` line-switch penalty)** |
| **Branch Fork Warnings** | Lists line color/station name passively | Automatically evaluates `lineDegree >= 3` at track forks (`Yamuna Bank`, `Ashok Park Main`, etc.) and highlights explicit `FORK ALERT` warnings |
| **Offline Availability & Speed** | Requires internet API calls, mobile data, and server round-trips | **100% offline** in C and browser JS; computes cross-NCR routes in **< 1 ms** with zero ads, trackers, or login walls |
| **Map Clarity** | Standard tiled images or external map widgets | Integrated **zero-blur Vector SVG map (`1200%` zoom)** + full interactive **Adjacency List Edge Inspector** |
| **Platform Footprint** | Mobile-focused consumer app | Unified codebase across **Browser Web App**, **Native Win32 C Desktop App**, and **Terminal CLI** |

> **Scope Note:** Official commuter apps incorporate live train arrival schedules, station parking/gate advisories, and QR ticketing via DMRC servers, whereas `MetroGraph` focuses on deterministic offline graph routing, multi-objective optimization, topological safety alerts, and transparent DSA visualization.

---

## Network Coverage (`11` Lines · `262` Stations · `279` Tracks)

| Line | Corridor |
| :--- | :--- |
| **Red** | Shaheed Sthal (New Bus Adda) ↔ Rithala |
| **Yellow** | Samaypur Badli ↔ HUDA City Centre |
| **Blue** | Dwarka Sector 21 ↔ Noida Electronic City / Vaishali |
| **Green** | Inderlok / Kirti Nagar ↔ Brigadier Hoshiar Singh (Bahadurgarh) |
| **Violet** | Kashmere Gate ↔ Raja Nahar Singh |
| **Pink** | Majlis Park ↔ Shiv Vihar |
| **Magenta** | Janakpuri West ↔ Botanical Garden |
| **Grey** | Dwarka ↔ Dhansa Bus Stand |
| **Orange (Airport Express)** | New Delhi ↔ Yashobhoomi Dwarka Sector-25 |
| **Rapid Metro** | Sikanderpur ↔ Sector 55-56 / Cyber City |
| **Aqua Line** | Noida Sector 51 ↔ Depot Station |

---

## Repository Structure

```text
City_Metro_Route_Planner/
├── README.md                   # Complete project documentation & screenshots
├── .gitignore                  # Ignores compiled binaries, local IDE configs, and non-code files
├── graph.h                     # C data structures (Graph, Station, Node, Queue, Stack, RouteDetail)
├── graph.c                     # Adjacency list graph, BFS, State-Space Dijkstra, fare & fork engine
├── main.c                      # Interactive C Terminal CLI
├── main_gui.c                  # Native Windows Win32 + GDI+ graphical application
├── metro_data.txt              # Plaintext dataset (262 stations, 279 track edges, 11 lines)
├── delhi_metro_map.png         # High-resolution raster map asset (used by Win32 GUI)
├── delhi_metro_map.svg         # Scalable vector map asset
├── run.bat                     # Compile & run Terminal CLI (Windows)
├── run_gui.bat                 # Launch Win32 GUI window (Windows)
├── run_console_window.bat      # Launch standalone Console window (Windows)
├── run_webapp.bat              # Launch interactive Web App in browser (Windows)
├── screenshots/                # Verified UI screenshots embedded in README
│   ├── web_route_finder_fork.png
│   ├── gui_route_finder.png
│   ├── metro_lines.png
│   ├── hd_metro_map.png
│   └── graph_edges.png
└── webapp/
    ├── index.html              # Web App markup
    ├── style.css               # Responsive layout & design system
    ├── app.js                  # Graph engine, BFS, State-Space Dijkstra, SVG viewer, UI logic
    ├── metro_data.js           # Bundled JSON transit dataset matching metro_data.txt
    └── delhi_metro_map.svg     # Interactive zero-blur vector map
```

---

## Getting Started

### 1. Run the Web App (Live Online or Local)
* **Live Online (GitHub Pages):** Open **[https://prashantydv2007.github.io/City-Metro-Route-Planner/webapp/index.html](https://prashantydv2007.github.io/City-Metro-Route-Planner/webapp/index.html)** directly in any desktop or mobile browser.
* **Local Browser:** Open `webapp/index.html` directly in any modern browser, or double-click `run_webapp.bat` on Windows.

### 2. Compile & Run the C Applications (GCC / MinGW-w64)

```bash
# Compile Native Windows Desktop GUI (Win32 + GDI+)
gcc -Wall -Wextra -std=c11 main_gui.c graph.c -o metro_gui.exe -mwindows -lgdiplus -lshell32

# Compile Terminal Console Application (Windows)
gcc -Wall -Wextra -std=c11 main.c graph.c -o metro_planner.exe -lshell32

# Run CLI
./metro_planner.exe
```

On Windows, you can also double-click `run.bat`, `run_gui.bat`, or `run_console_window.bat`.
