# City Metro Route Planner (MetroGraph)

A multi-platform Delhi Metro & NCR route planning system built in **C** and **HTML/CSS/JavaScript**, modeling **262 stations**, **279 bidirectional track connections**, and **11 metro lines** as an adjacency list graph with **Breadth-First Search (BFS)** and **State-Space Dijkstra** pathfinding.

---

## Features

- **Dual Route Optimization Modes**
  - **Fewest Stops (BFS):** Uses Breadth-First Search with a FIFO Queue (`O(V + E)`) to compute the path with the minimum number of station stops.
  - **Minimum Transfers (State-Space Dijkstra):** Evaluates `(station, line)` pairs with a transfer penalty (`1000` per line change + `1` per stop) to minimize line interchanges.
  - **Path Reconstruction:** Uses a LIFO Stack to reverse parent pointers from destination back to origin.
- **DMRC Distance-Based Fare Calculation**
  - Computes ticket fares from total route distance (`km`) using official DMRC distance slabs:
    - `0 – 2.0 km` : Rs 10
    - `2.0 – 5.0 km` : Rs 20
    - `5.0 – 12.0 km` : Rs 30
    - `12.0 – 21.0 km` : Rs 40
    - `21.0 – 32.0 km` : Rs 50
    - `> 32.0 km` : Rs 60
- **Train Signboard Guidance & Track Fork Alerts**
  - Traces forward along the active line to identify the terminal station heading (e.g., `Towards Noida City Centre`).
  - Checks same-line vertex degree (`degree >= 3`) to detect track splits (such as **Yamuna Bank**, **Ashok Park Main**, **Dhaula Kuan**, and **DLF Phase 2**) and alerts commuters to verify the incoming train's destination board.
- **Interactive Web Application (`webapp/` & GitHub Pages Ready)**
  - Searchable station dropdowns (`262` stations A–Z), quick swap, sample routes, live DSA traversal telemetry, and a step-by-step journey timeline.
  - **Metro Lines Explorer:** Browse all **11 lines** (`Red`, `Yellow`, `Blue`, `Green`, `Violet`, `Pink`, `Magenta`, `Grey`, `Orange / Airport`, `Rapid`, `Aqua`) and set stations directly as Origin or Destination.
  - **HD Vector Map Viewer:** Zero-blur SVG Delhi Metro map with mouse-wheel/double-click zoom (up to `1200%`), drag-to-pan, and full-screen mode.
  - **Graph Edges Inspector:** Searchable live view of each station's adjacency list (`neighbor`, `line`, `distance`, `time`).
- **Native Windows Desktop GUI & Terminal CLI**
  - **Win32 + GDI+ GUI (`main_gui.c`):** Native desktop window with Route Finder, Metro Lines, interactive `1x–10x` map viewer (`delhi_metro_map.png`), and Graph Inspector.
  - **Console Application (`main.c`):** Interactive CLI menu to inspect stations, connections, map viewer, and shortest routes, with binary graph export (`metro_data.bin`).

---

## Network Coverage (`262` Stations · `279` Tracks · `11` Lines)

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

## Project Structure

```text
City_Metro_Route_Planner/
├── index.html                  # Root web entry point (launches webapp/index.html for GitHub Pages)
├── README.md                   # Project documentation
├── .gitignore                  # Git ignore rules
├── graph.h                     # Struct definitions (Graph, Station, Node, Queue, Stack, RouteDetail)
├── graph.c                     # Adjacency list graph, BFS, State-Space Dijkstra, fare & fork logic, I/O
├── main.c                      # Terminal CLI application
├── main_gui.c                  # Native Windows Win32 & GDI+ graphical application
├── metro_data.txt              # Transit dataset (262 stations, 279 track edges, 11 lines)
├── delhi_metro_map.svg         # Vector map asset
├── delhi_metro_map.png         # High-resolution raster map asset (used by Win32 GUI)
├── run.bat                     # Compile & run Terminal CLI (Windows)
├── run_gui.bat                 # Launch Win32 GUI window (Windows)
├── run_console_window.bat      # Launch standalone Console window (Windows)
├── run_webapp.bat              # Open interactive Web App in browser (Windows)
└── webapp/
    ├── index.html              # Web App UI markup
    ├── style.css               # Responsive styling and layout
    ├── app.js                  # Graph engine, BFS, State-Space Dijkstra, map viewer, UI controller
    ├── metro_data.js           # Pre-bundled JSON dataset matching metro_data.txt
    └── delhi_metro_map.svg     # Interactive HD vector map
```

---

## Getting Started

### 1. Run the Web App

- **Locally:** Open `index.html` (or `webapp/index.html`) directly in any modern web browser, or double-click `run_webapp.bat` on Windows.
- **GitHub Pages Hosting:**
  1. Push this repository to GitHub.
  2. Open **Settings → Pages** in your GitHub repository.
  3. Set **Source** to **Deploy from a branch**, select branch **`main`** and folder **`/ (root)`**, and click **Save**.
  4. Your live web app will be available at `https://<your-username>.github.io/<repo-name>/`.

### 2. Compile & Run the C Applications (GCC / MinGW-w64)

```bash
# Compile Native Windows GUI (Win32 + GDI+)
gcc -Wall -Wextra -std=c11 main_gui.c graph.c -o metro_gui.exe -mwindows -lgdiplus -lshell32

# Compile Terminal Console Application (Windows)
gcc -Wall -Wextra -std=c11 main.c graph.c -o metro_planner.exe -lshell32

# Run CLI
./metro_planner.exe
```

On Windows, you can also run `run.bat`, `run_gui.bat`, or `run_console_window.bat`.

---

## Core Data Structures & Complexity

- **Graph Representation:** Adjacency list (`struct Station stations[MAX]` with linked `struct Node* head`) storing destination index, line name, distance (`km`), and travel time (`min`) in `O(V + E)` space.
- **BFS Shortest-Hop Search:** Explores unweighted vertices via `struct Queue` in `O(V + E)` time, followed by `struct Stack` path reversal.
- **State-Space Dijkstra:** Searches `(station, line)` states (`numStations * 13` states) minimizing `interchanges * 1000 + stops` so commuters can trade extra stops for fewer transfers.
