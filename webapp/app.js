/* ============================================================================
 * MetroGraph Web Application — Exact DSA Parity with graph.c (C11 Engine)
 * Complete Delhi Metro & NCR Network: 11 Lines, 262 Stations, 279 Track Edges
 * ============================================================================ */

(function () {
  "use strict";

  const LINES = [
    { key: "Red",     label: "Red",     title: "Red Line (Line 1)",        corridor: "Shaheed Sthal ↔ Rithala",              color: "#DC2626", soft: "#FEF2F2", text: "#B91C1C", border: "#FECACA" },
    { key: "Yellow",  label: "Yellow",  title: "Yellow Line (Line 2)",     corridor: "Samaypur Badli ↔ HUDA City Centre",    color: "#D99B00", soft: "#FEFCE8", text: "#A16207", border: "#FDE68A" },
    { key: "Blue",    label: "Blue",    title: "Blue Line (Lines 3 & 4)",  corridor: "Dwarka Sec 21 ↔ Noida / Vaishali",     color: "#2563EB", soft: "#EFF6FF", text: "#1D4ED8", border: "#BFDBFE" },
    { key: "Green",   label: "Green",   title: "Green Line (Line 5)",      corridor: "Inderlok / Kirti Nagar ↔ Bahadurgarh", color: "#16A34A", soft: "#F0FDF4", text: "#15803D", border: "#BBF7D0" },
    { key: "Violet",  label: "Violet",  title: "Violet Line (Line 6)",     corridor: "Kashmere Gate ↔ Raja Nahar Singh",     color: "#7C3AED", soft: "#F5F3FF", text: "#6D28D9", border: "#DDD6FE" },
    { key: "Pink",    label: "Pink",    title: "Pink Line (Line 7)",       corridor: "Majlis Park ↔ Shiv Vihar",             color: "#DB2777", soft: "#FDF2F8", text: "#BE185D", border: "#FBCFE8" },
    { key: "Magenta", label: "Magenta", title: "Magenta Line (Line 8)",    corridor: "Janakpuri West ↔ Botanical Garden",    color: "#A21CAF", soft: "#FAF5FF", text: "#86198F", border: "#E9D5FF" },
    { key: "Grey",    label: "Grey",    title: "Grey Line (Line 9)",       corridor: "Dwarka ↔ Dhansa Bus Stand",            color: "#64748B", soft: "#F1F5F9", text: "#475569", border: "#CBD5E1" },
    { key: "Orange",  label: "Airport", title: "Airport Express (Orange)", corridor: "New Delhi ↔ Yashobhoomi Sec-25",       color: "#EA580C", soft: "#FFF7ED", text: "#C2410C", border: "#FED7AA" },
    { key: "Rapid",   label: "Rapid",   title: "Rapid Metro Gurgaon",      corridor: "Sikanderpur ↔ Sector 55-56 / Cyber",   color: "#0284C7", soft: "#F0F9FF", text: "#0369A1", border: "#BAE6FD" },
    { key: "Aqua",    label: "Aqua",    title: "Aqua Line (Noida Metro)",  corridor: "Noida Sec 51 ↔ Depot Station",         color: "#0D9488", soft: "#F0FDFA", text: "#0F766E", border: "#99F6E4" }
  ];

  const LINE_MAP = {};
  LINES.forEach((l, idx) => { LINE_MAP[l.key] = { ...l, code: idx }; });

  function getLineMeta(key) {
    return LINE_MAP[key] || { key, label: key, title: key, corridor: "", color: "#64748B", soft: "#F1F5F9", text: "#334155", border: "#CBD5E1", code: 11 };
  }

  // =========================================================================
  // MODULE 1: Core Graph Adjacency List, Queue & Stack (mirrors graph.h/.c)
  // =========================================================================
  class MetroGraph {
    constructor(rawData) {
      this.stations = rawData.stations.map((name, id) => ({
        id,
        name,
        edges: [] // Adjacency list nodes: { dest, line, distance, time }
      }));
      this.uniqueEdgeCount = 0;

      for (const [u, v, line, dist, time] of rawData.edges) {
        this.addConnection(u, v, line, dist, time);
      }

      // Precompute ordered station IDs per line
      this.lineStations = {};
      LINES.forEach((l) => { this.lineStations[l.key] = []; });
      for (const st of this.stations) {
        const seen = new Set();
        for (const e of st.edges) {
          if (!seen.has(e.line) && this.lineStations[e.line]) {
            seen.add(e.line);
            this.lineStations[e.line].push(st.id);
          }
        }
      }
    }

    addConnection(u, v, line, distance, time) {
      if (u < 0 || u >= this.stations.length || v < 0 || v >= this.stations.length || u === v) return;
      this.stations[u].edges.push({ dest: v, line, distance, time });
      this.stations[v].edges.push({ dest: u, line, distance, time });
      this.uniqueEdgeCount++;
    }

    getEdge(u, v) {
      return this.stations[u].edges.find((e) => e.dest === v) || null;
    }

    getStationLines(id) {
      const seen = [];
      for (const e of this.stations[id].edges) {
        if (!seen.includes(e.line)) seen.push(e.line);
      }
      return seen;
    }

    // Exact DMRC distance-based fare slabs (same as calculateFare in graph.c)
    calculateFare(distanceKm) {
      if (distanceKm <= 2.0)  return 10;
      if (distanceKm <= 5.0)  return 20;
      if (distanceKm <= 12.0) return 30;
      if (distanceKm <= 21.0) return 40;
      if (distanceKm <= 32.0) return 50;
      return 60;
    }

    // Exact terminus signboard finder (same as findTerminalStation in graph.c)
    findTerminalStation(from, to, line) {
      const visited = new Uint8Array(this.stations.length);
      let prev = from;
      let curr = to;
      visited[from] = 1;
      visited[to] = 1;

      while (true) {
        let next = -1;
        for (const e of this.stations[curr].edges) {
          if (e.dest !== prev && !visited[e.dest] && e.line === line) {
            next = e.dest;
            break;
          }
        }
        if (next === -1) return curr;
        visited[next] = 1;
        prev = curr;
        curr = next;
      }
    }

    // Exact track-fork detector (degree >= 3 on same line -> fork alert)
    getLineDegree(u, line) {
      let count = 0;
      for (const e of this.stations[u].edges) {
        if (e.line === line) count++;
      }
      return count;
    }

    // Exact BFS + State-Space Dijkstra + LIFO Stack reconstruction
    computeRoute(start, dest, preferMinInterchange) {
      const t0 = performance.now();
      const n = this.stations.length;

      if (start === dest) {
        return {
          found: true,
          preferMinInterchange,
          totalStops: 0,
          totalDistanceKm: 0,
          totalTimeMin: 0,
          totalFareRs: 0,
          numInterchanges: 0,
          elapsedMs: (performance.now() - t0).toFixed(2),
          visitedCount: 1,
          edgesScanned: 0,
          steps: [{
            stationId: start,
            stationName: this.stations[start].name,
            outLine: "",
            outDistKm: 0,
            outTimeMin: 0,
            boardTowards: "",
            isInterchange: false,
            prevLine: "",
            isForkStation: false
          }]
        };
      }

      let path = [];
      let found = false;
      let visitedCount = 0;
      let edgesScanned = 0;

      if (!preferMinInterchange) {
        // Standard BFS using FIFO Queue — O(V + E)
        const visited = new Uint8Array(n);
        const parent = new Int32Array(n).fill(-1);
        const queue = [];
        let front = 0;

        visited[start] = 1;
        visitedCount = 1;
        queue.push(start);

        while (front < queue.length) {
          const curr = queue[front++];
          if (curr === dest) {
            found = true;
            break;
          }
          for (const e of this.stations[curr].edges) {
            edgesScanned++;
            if (!visited[e.dest]) {
              visited[e.dest] = 1;
              visitedCount++;
              parent[e.dest] = curr;
              queue.push(e.dest);
            }
          }
        }

        // LIFO Stack backtracking to reverse parent[] pointers
        if (found) {
          const stack = [];
          for (let cur = dest; cur !== -1; cur = parent[cur]) {
            stack.push(cur);
          }
          while (stack.length > 0) {
            path.push(stack.pop());
          }
        }
      } else {
        // State-Space Dijkstra minimizing (interchanges * 1000 + stops)
        const INF = 1e9;
        const NUM_L = 13;
        const totalStates = n * NUM_L;
        const distCost = new Int32Array(totalStates).fill(INF);
        const used = new Uint8Array(totalStates);
        const prevState = new Int32Array(totalStates).fill(-1);

        const startState = start * NUM_L + 12;
        distCost[startState] = 0;

        for (let iter = 0; iter < totalStates; iter++) {
          let u = -1;
          let best = INF;
          for (let i = 0; i < totalStates; i++) {
            if (!used[i] && distCost[i] < best) {
              best = distCost[i];
              u = i;
            }
          }
          if (u === -1) break;
          used[u] = 1;
          visitedCount++;

          const uStation = Math.floor(u / NUM_L);
          if (uStation === dest) break;
          const uLine = u % NUM_L;

          for (const e of this.stations[uStation].edges) {
            edgesScanned++;
            const eLine = getLineMeta(e.line).code;
            const vState = e.dest * NUM_L + eLine;
            const penalty = (uLine === 12 || uLine === eLine) ? 0 : 1000;
            const newCost = distCost[u] + penalty + 1;
            if (newCost < distCost[vState]) {
              distCost[vState] = newCost;
              prevState[vState] = u;
            }
          }
        }

        let bestDestState = -1;
        let bestDestCost = INF;
        for (let l = 0; l < 12; l++) {
          const st = dest * NUM_L + l;
          if (distCost[st] < bestDestCost) {
            bestDestCost = distCost[st];
            bestDestState = st;
          }
        }

        if (bestDestState !== -1) {
          found = true;
          const stack = [];
          for (let cur = bestDestState; cur !== -1; cur = prevState[cur]) {
            stack.push(Math.floor(cur / NUM_L));
          }
          while (stack.length > 0) {
            path.push(stack.pop());
          }
        }
      }

      const elapsedMs = (performance.now() - t0).toFixed(2);
      if (!found) {
        return { found: false, elapsedMs, visitedCount, edgesScanned };
      }

      const edges = [];
      let totalDist = 0;
      let totalTime = 0;
      for (let i = 0; i < path.length - 1; i++) {
        const e = this.getEdge(path[i], path[i + 1]);
        edges.push(e);
        if (e) {
          totalDist += e.distance;
          totalTime += e.time;
        }
      }

      let numInterchanges = 0;
      const steps = path.map((stId, i) => {
        const outEdge = i < edges.length ? edges[i] : null;
        const prevEdge = i > 0 ? edges[i - 1] : null;
        const isInterchange = Boolean(prevEdge && outEdge && prevEdge.line !== outEdge.line);
        if (isInterchange) numInterchanges++;

        let boardTowards = "";
        let isForkStation = false;
        if (outEdge) {
          const termId = this.findTerminalStation(stId, path[i + 1], outEdge.line);
          boardTowards = this.stations[termId].name;
          isForkStation = this.getLineDegree(stId, outEdge.line) >= 3;
        }

        return {
          stationId: stId,
          stationName: this.stations[stId].name,
          outLine: outEdge ? outEdge.line : "",
          outDistKm: outEdge ? outEdge.distance : 0,
          outTimeMin: outEdge ? outEdge.time : 0,
          boardTowards,
          isInterchange,
          prevLine: prevEdge ? prevEdge.line : "",
          isForkStation
        };
      });

      return {
        found: true,
        preferMinInterchange,
        totalStops: path.length - 1,
        totalDistanceKm: totalDist,
        totalTimeMin: totalTime,
        totalFareRs: this.calculateFare(totalDist),
        numInterchanges,
        elapsedMs,
        visitedCount,
        edgesScanned,
        steps
      };
    }
  }

  // =========================================================================
  // INITIALIZE GRAPH & UI STATE
  // =========================================================================
  const metro = new MetroGraph(window.METRO_DATA);
  const sortedStations = [...metro.stations].sort((a, b) => a.name.localeCompare(b.name));

  let selectedOriginId = -1;
  let selectedDestId = -1;
  let preferMinInterchange = false;
  let activeLineFilter = "ALL";
  let activeGraphFilter = "ALL";

  // DOM References
  const appShell = document.getElementById("appShell");
  const statV = document.getElementById("statV");
  const statE = document.getElementById("statE");
  statV.textContent = metro.stations.length;
  statE.textContent = metro.uniqueEdgeCount;

  const originInput = document.getElementById("originInput");
  const originMenu  = document.getElementById("originMenu");
  const destInput   = document.getElementById("destInput");
  const destMenu    = document.getElementById("destMenu");

  const btnSwap      = document.getElementById("btnSwap");
  const modeBfs      = document.getElementById("modeBfs");
  const modeInt      = document.getElementById("modeInt");
  const btnFindRoute = document.getElementById("btnFindRoute");

  const mStops       = document.getElementById("mStops");
  const mDist        = document.getElementById("mDist");
  const mFare        = document.getElementById("mFare");
  const mTime        = document.getElementById("mTime");
  const telemetryBar = document.getElementById("telemetryBar");
  const telAlgo      = document.getElementById("telAlgo");
  const telDetails   = document.getElementById("telDetails");
  const timelineSub  = document.getElementById("timelineSub");
  const timelineBody = document.getElementById("timelineBody");

  const toastEl = document.getElementById("toast");
  let toastTimer = null;
  function showToast(msg) {
    toastEl.textContent = msg;
    toastEl.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastEl.classList.remove("show"), 2600);
  }

  // =========================================================================
  // NAVIGATION TABS
  // =========================================================================
  const navButtons = document.querySelectorAll(".nav-item");
  const pages = document.querySelectorAll(".page");

  function switchPage(pageKey) {
    navButtons.forEach((btn) => btn.classList.toggle("active", btn.dataset.page === pageKey));
    pages.forEach((sec) => sec.classList.toggle("active", sec.id === "page-" + pageKey));
    if (pageKey !== "map") {
      appShell.classList.remove("full-map");
      document.getElementById("btnMapFull").textContent = "Full Screen";
    }
    if (pageKey === "map") {
      requestAnimationFrame(() => fitMapToViewport());
    }
  }

  navButtons.forEach((btn) => {
    btn.addEventListener("click", () => switchPage(btn.dataset.page));
  });

  // =========================================================================
  // SEARCHABLE STATION DROPDOWNS (NO AUTO-SEARCH ON PICK!)
  // =========================================================================
  function clearRouteDisplay(hintText) {
    mStops.textContent = "--";
    mDist.textContent = "--";
    mFare.textContent = "--";
    mTime.textContent = "--";
    telemetryBar.classList.add("hidden");
    timelineSub.textContent = hintText || "Click Find Route to compute your journey";
  }

  function setupCombo(inputEl, menuEl, isOrigin) {
    let highlightIdx = -1;

    function renderMenu(query) {
      const q = (query || "").trim().toLowerCase();
      const matches = q
        ? sortedStations.filter((s) => s.name.toLowerCase().includes(q))
        : sortedStations;

      const activeId = isOrigin ? selectedOriginId : selectedDestId;
      highlightIdx = -1;

      if (matches.length === 0) {
        menuEl.innerHTML = `<div class="combo-empty">No matching station found</div>`;
        return;
      }

      const frag = document.createDocumentFragment();
      for (const st of matches) {
        const div = document.createElement("div");
        div.className = "combo-option" + (st.id === activeId ? " selected" : "");
        div.dataset.id = st.id;

        const nameSpan = document.createElement("span");
        nameSpan.textContent = st.name;

        const dots = document.createElement("span");
        dots.className = "combo-dots";
        for (const lKey of metro.getStationLines(st.id)) {
          const d = document.createElement("span");
          d.className = "combo-dot";
          d.style.background = getLineMeta(lKey).color;
          d.title = lKey + " Line";
          dots.appendChild(d);
        }

        div.appendChild(nameSpan);
        div.appendChild(dots);
        div.addEventListener("mousedown", (ev) => {
          ev.preventDefault();
          selectStation(st.id);
        });
        frag.appendChild(div);
      }
      menuEl.innerHTML = "";
      menuEl.appendChild(frag);
    }

    function openMenu() {
      // Close other menu
      (isOrigin ? destMenu : originMenu).classList.remove("open");
      renderMenu(inputEl.value === getSelectedName() ? "" : inputEl.value);
      menuEl.classList.add("open");
    }

    function closeMenu() {
      menuEl.classList.remove("open");
    }

    function getSelectedName() {
      const id = isOrigin ? selectedOriginId : selectedDestId;
      return id >= 0 ? metro.stations[id].name : "";
    }

    function selectStation(id) {
      if (isOrigin) selectedOriginId = id;
      else selectedDestId = id;
      inputEl.value = metro.stations[id].name;
      closeMenu();
      // Deliberately DO NOT auto-run route search — wait for user to click Find Route!
      clearRouteDisplay("Stations updated — click Find Route to calculate");
    }

    inputEl.addEventListener("focus", () => {
      inputEl.select();
      openMenu();
    });

    inputEl.addEventListener("input", () => {
      if (isOrigin) selectedOriginId = -1;
      else selectedDestId = -1;
      renderMenu(inputEl.value);
      menuEl.classList.add("open");
    });

    inputEl.addEventListener("keydown", (ev) => {
      const opts = menuEl.querySelectorAll(".combo-option");
      if (ev.key === "ArrowDown") {
        ev.preventDefault();
        if (!menuEl.classList.contains("open")) openMenu();
        highlightIdx = Math.min(highlightIdx + 1, opts.length - 1);
        opts.forEach((o, i) => o.classList.toggle("highlighted", i === highlightIdx));
        if (opts[highlightIdx]) opts[highlightIdx].scrollIntoView({ block: "nearest" });
      } else if (ev.key === "ArrowUp") {
        ev.preventDefault();
        highlightIdx = Math.max(highlightIdx - 1, 0);
        opts.forEach((o, i) => o.classList.toggle("highlighted", i === highlightIdx));
        if (opts[highlightIdx]) opts[highlightIdx].scrollIntoView({ block: "nearest" });
      } else if (ev.key === "Enter") {
        ev.preventDefault();
        if (menuEl.classList.contains("open") && opts.length > 0) {
          const target = opts[highlightIdx >= 0 ? highlightIdx : 0];
          selectStation(Number(target.dataset.id));
        }
      } else if (ev.key === "Escape") {
        closeMenu();
      }
    });

    inputEl.addEventListener("blur", () => {
      setTimeout(() => {
        closeMenu();
        // Auto-match exact typed name if user didn't click an option
        const typed = inputEl.value.trim().toLowerCase();
        if (typed && (isOrigin ? selectedOriginId : selectedDestId) === -1) {
          const exact = metro.stations.find((s) => s.name.toLowerCase() === typed);
          if (exact) {
            if (isOrigin) selectedOriginId = exact.id;
            else selectedDestId = exact.id;
            inputEl.value = exact.name;
          }
        }
      }, 140);
    });

    const caretBtn = document.querySelector(`.combo-caret[data-for="${isOrigin ? "origin" : "dest"}"]`);
    caretBtn.addEventListener("mousedown", (ev) => {
      ev.preventDefault();
      if (menuEl.classList.contains("open")) closeMenu();
      else {
        inputEl.focus();
        openMenu();
      }
    });
  }

  setupCombo(originInput, originMenu, true);
  setupCombo(destInput, destMenu, false);

  function setOriginByName(name) {
    const st = metro.stations.find((s) => s.name.toLowerCase() === name.toLowerCase());
    if (st) {
      selectedOriginId = st.id;
      originInput.value = st.name;
    }
  }

  function setDestByName(name) {
    const st = metro.stations.find((s) => s.name.toLowerCase() === name.toLowerCase());
    if (st) {
      selectedDestId = st.id;
      destInput.value = st.name;
    }
  }

  // Swap button
  btnSwap.addEventListener("click", () => {
    const tmpId = selectedOriginId;
    selectedOriginId = selectedDestId;
    selectedDestId = tmpId;
    originInput.value = selectedOriginId >= 0 ? metro.stations[selectedOriginId].name : "";
    destInput.value = selectedDestId >= 0 ? metro.stations[selectedDestId].name : "";
    clearRouteDisplay("Stations swapped — click Find Route to calculate");
  });

  // Optimization mode toggle
  modeBfs.addEventListener("click", () => {
    preferMinInterchange = false;
    modeBfs.classList.add("active");
    modeInt.classList.remove("active");
    if (selectedOriginId >= 0 && selectedDestId >= 0 && !telemetryBar.classList.contains("hidden")) {
      runRouteSearch();
    }
  });

  modeInt.addEventListener("click", () => {
    preferMinInterchange = true;
    modeInt.classList.add("active");
    modeBfs.classList.remove("active");
    if (selectedOriginId >= 0 && selectedDestId >= 0 && !telemetryBar.classList.contains("hidden")) {
      runRouteSearch();
    }
  });

  // =========================================================================
  // ROUTE COMPUTATION & TIMELINE RENDERING
  // =========================================================================
  function runRouteSearch() {
    // Allow matching exact station name typed directly
    if (selectedOriginId === -1 && originInput.value.trim()) {
      const s = metro.stations.find((x) => x.name.toLowerCase() === originInput.value.trim().toLowerCase());
      if (s) selectedOriginId = s.id;
    }
    if (selectedDestId === -1 && destInput.value.trim()) {
      const s = metro.stations.find((x) => x.name.toLowerCase() === destInput.value.trim().toLowerCase());
      if (s) selectedDestId = s.id;
    }

    if (selectedOriginId < 0 || selectedDestId < 0) {
      showToast("Please select both an Origin and a Destination station first.");
      return;
    }

    const res = metro.computeRoute(selectedOriginId, selectedDestId, preferMinInterchange);

    if (!res.found) {
      clearRouteDisplay("No route found between selected stations");
      timelineBody.innerHTML = `<div class="empty-state"><div class="empty-title">No Route Found</div><p class="empty-desc">Unable to find a connecting path between those two stations.</p></div>`;
      return;
    }

    // Update metric cards
    mStops.textContent = `${res.totalStops} ${res.totalStops === 1 ? "Stop" : "Stops"}`;
    mDist.textContent  = `${res.totalDistanceKm.toFixed(1)} km`;
    mFare.textContent  = `Rs. ${res.totalFareRs}`;
    const trLabel = res.numInterchanges === 1 ? "1 Transfer" : `${res.numInterchanges} Transfers`;
    mTime.textContent  = `${res.totalTimeMin} min | ${trLabel}`;

    // Update DSA Telemetry Bar
    telemetryBar.classList.remove("hidden");
    telAlgo.textContent = res.preferMinInterchange ? "State-Space Dijkstra" : "BFS · O(V + E)";
    telDetails.textContent = res.preferMinInterchange
      ? `Evaluated ${res.visitedCount} (station, line) states · ${res.edgesScanned} edge relaxations · Stack reversed ${res.steps.length} stops in ${res.elapsedMs} ms`
      : `Visited ${res.visitedCount}/${metro.stations.length} vertices via FIFO Queue · ${res.edgesScanned} adjacency edges scanned · LIFO Stack reversed ${res.steps.length} stops in ${res.elapsedMs} ms`;

    timelineSub.textContent = res.preferMinInterchange
      ? "Mode: Minimum Transfers (State-Space Dijkstra)"
      : "Mode: Fewest Stops (Breadth-First Search)";

    // Render step-by-step timeline
    const list = document.createElement("div");
    list.className = "timeline-list";

    res.steps.forEach((step, idx) => {
      const isFirst = idx === 0;
      const isLast = idx === res.steps.length - 1;
      const lineMeta = step.outLine ? getLineMeta(step.outLine) : (idx > 0 ? getLineMeta(res.steps[idx - 1].outLine) : getLineMeta("Grey"));

      const row = document.createElement("div");
      row.className = "step-row";

      // Rail (dot + connecting track line)
      const rail = document.createElement("div");
      rail.className = "step-rail";

      const dot = document.createElement("div");
      dot.className = "step-dot" +
        (isFirst ? " is-origin" : "") +
        (isLast ? " is-dest" : "") +
        (step.isInterchange ? " is-interchange" : "");
      dot.style.borderColor = lineMeta.color;
      rail.appendChild(dot);

      if (!isLast) {
        const seg = document.createElement("div");
        seg.className = "step-line";
        seg.style.background = lineMeta.color;
        rail.appendChild(seg);
      }

      // Main details
      const main = document.createElement("div");
      main.className = "step-main";

      const title = document.createElement("div");
      title.className = "step-name";
      title.textContent = `${idx + 1}. ${step.stationName}`;
      main.appendChild(title);

      if (!isLast && step.outLine) {
        const meta = document.createElement("div");
        meta.className = "step-meta";

        const pill = document.createElement("span");
        pill.className = "line-pill";
        pill.textContent = `${step.outLine} Line`;
        pill.style.background = lineMeta.soft;
        pill.style.color = lineMeta.text;
        pill.style.borderColor = lineMeta.border;

        const info = document.createElement("span");
        info.textContent = `Board train: Towards ${step.boardTowards}  |  ${step.outDistKm.toFixed(1)} km  |  ${step.outTimeMin} min`;

        meta.appendChild(pill);
        meta.appendChild(info);
        main.appendChild(meta);

        if (step.isForkStation) {
          const fork = document.createElement("div");
          fork.className = "fork-alert";
          fork.innerHTML =
            `<strong>FORK ALERT (${step.stationName}):</strong> ${step.outLine} Line splits into multiple branches here (line degree &ge; 3). ` +
            `Check the front LED signboard before boarding and ensure the train is marked <strong>&ldquo;Towards ${escapeHtml(step.boardTowards)}&rdquo;</strong>.`;
          main.appendChild(fork);
        }
      } else if (isLast) {
        const meta = document.createElement("div");
        meta.className = "step-meta";
        meta.textContent = isFirst
          ? "Origin and Destination are the same station."
          : `Arrived at Destination · Total ${res.totalStops} stops · ${res.totalDistanceKm.toFixed(1)} km · Rs. ${res.totalFareRs}`;
        main.appendChild(meta);
      }

      // Right badge
      const right = document.createElement("div");
      right.className = "step-right";
      if (isFirst) {
        right.innerHTML = `<span class="tag-badge tag-origin">ORIGIN</span>`;
      } else if (isLast) {
        right.innerHTML = `<span class="tag-badge tag-dest">DESTINATION</span>`;
      } else if (step.isInterchange) {
        right.innerHTML = `<span class="tag-badge tag-interchange">Interchange: ${escapeHtml(step.prevLine)} &rarr; ${escapeHtml(step.outLine)}</span>`;
      }

      row.appendChild(rail);
      row.appendChild(main);
      row.appendChild(right);
      list.appendChild(row);
    });

    timelineBody.innerHTML = "";
    timelineBody.appendChild(list);
  }

  btnFindRoute.addEventListener("click", runRouteSearch);

  // Quick sample route chips
  document.querySelectorAll(".quick-chip").forEach((chip) => {
    chip.addEventListener("click", () => {
      setOriginByName(chip.dataset.from);
      setDestByName(chip.dataset.to);
      runRouteSearch();
    });
  });

  function escapeHtml(str) {
    return str.replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;", "'": "&#39;" }[c]));
  }

  // =========================================================================
  // PAGE 2: ALL 11 METRO LINES EXPLORER
  // =========================================================================
  const linePillsEl = document.getElementById("linePills");
  const linesContainer = document.getElementById("linesContainer");

  function renderLinePills(container, activeKey, onSelect) {
    container.innerHTML = "";
    const allBtn = document.createElement("button");
    allBtn.type = "button";
    allBtn.className = "filter-pill" + (activeKey === "ALL" ? " active" : "");
    allBtn.textContent = "All Lines";
    allBtn.addEventListener("click", () => onSelect("ALL"));
    container.appendChild(allBtn);

    for (const l of LINES) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "filter-pill" + (activeKey === l.key ? " active" : "");
      btn.innerHTML = `<span class="pill-dot" style="background:${l.color}"></span><span>${l.label}</span>`;
      btn.addEventListener("click", () => onSelect(l.key));
      container.appendChild(btn);
    }
  }

  function renderLinesPage() {
    renderLinePills(linePillsEl, activeLineFilter, (key) => {
      activeLineFilter = key;
      renderLinesPage();
    });

    if (activeLineFilter === "ALL") {
      const grid = document.createElement("div");
      grid.className = "lines-grid";

      for (const l of LINES) {
        const count = metro.lineStations[l.key].length;
        const card = document.createElement("div");
        card.className = "line-card";
        card.innerHTML = `
          <div class="line-card-bar" style="background:${l.color}"></div>
          <div class="line-card-title">${l.title}</div>
          <div class="line-card-sub">${l.corridor}</div>
          <div class="line-card-foot">
            <span class="count-chip" style="background:${l.soft};color:${l.text};border-color:${l.border}">${count} Stations</span>
            <span class="view-link" style="color:${l.text}">View Stops &rarr;</span>
          </div>
        `;
        card.addEventListener("click", () => {
          activeLineFilter = l.key;
          renderLinesPage();
        });
        grid.appendChild(card);
      }

      linesContainer.innerHTML = "";
      linesContainer.appendChild(grid);
    } else {
      const l = getLineMeta(activeLineFilter);
      const ids = metro.lineStations[l.key] || [];
      const card = document.createElement("div");
      card.className = "line-detail-card";

      const head = document.createElement("div");
      head.className = "line-detail-head";
      head.innerHTML = `
        <div>
          <div style="display:flex;align-items:center;gap:10px;">
            <span style="width:12px;height:12px;border-radius:50%;background:${l.color};display:inline-block;"></span>
            <strong style="font-size:16px;">${l.title}</strong>
            <span class="count-chip" style="background:${l.soft};color:${l.text};border-color:${l.border}">${ids.length} Stations</span>
          </div>
          <div style="font-size:12.5px;color:#64748b;margin-top:3px;">${l.corridor}</div>
        </div>
        <button type="button" class="tool-btn" id="btnBackAllLines">&larr; All Lines</button>
      `;

      const grid = document.createElement("div");
      grid.className = "station-grid";

      ids.forEach((stId, i) => {
        const st = metro.stations[stId];
        const tile = document.createElement("div");
        tile.className = "station-tile";

        const left = document.createElement("div");
        left.className = "station-tile-left";
        left.innerHTML = `<span class="station-num">${String(i + 1).padStart(2, "0")}</span><span class="station-tile-name" title="${escapeHtml(st.name)}">${escapeHtml(st.name)}</span>`;

        const btns = document.createElement("div");
        btns.className = "station-tile-btns";

        const bFrom = document.createElement("button");
        bFrom.type = "button";
        bFrom.className = "mini-btn";
        bFrom.textContent = "From";
        bFrom.addEventListener("click", () => {
          selectedOriginId = stId;
          originInput.value = st.name;
          clearRouteDisplay("Origin updated — click Find Route to calculate");
          showToast(`Origin set to ${st.name}`);
        });

        const bTo = document.createElement("button");
        bTo.type = "button";
        bTo.className = "mini-btn";
        bTo.textContent = "To";
        bTo.addEventListener("click", () => {
          selectedDestId = stId;
          destInput.value = st.name;
          clearRouteDisplay("Destination updated — click Find Route to calculate");
          showToast(`Destination set to ${st.name}`);
        });

        btns.appendChild(bFrom);
        btns.appendChild(bTo);
        tile.appendChild(left);
        tile.appendChild(btns);
        grid.appendChild(tile);
      });

      card.appendChild(head);
      card.appendChild(grid);
      linesContainer.innerHTML = "";
      linesContainer.appendChild(card);

      document.getElementById("btnBackAllLines").addEventListener("click", () => {
        activeLineFilter = "ALL";
        renderLinesPage();
      });
    }
  }

  renderLinesPage();

  // =========================================================================
  // PAGE 3: ZERO-BLUR HD VECTOR SVG MAP VIEWER (PAN + ZOOM UP TO 1200%)
  // =========================================================================
  const mapViewport = document.getElementById("mapViewport");
  const mapStage    = document.getElementById("mapStage");
  const mapImage    = document.getElementById("mapImage");
  const zoomReadout = document.getElementById("zoomReadout");
  const mapBadge    = document.getElementById("mapBadge");
  const btnZoomIn   = document.getElementById("btnZoomIn");
  const btnZoomOut  = document.getElementById("btnZoomOut");
  const btnZoomReset= document.getElementById("btnZoomReset");
  const btnMapFull  = document.getElementById("btnMapFull");

  let mapScale = 1;
  let baseScale = 1;
  let panX = 0;
  let panY = 0;
  let isDraggingMap = false;
  let dragStartX = 0;
  let dragStartY = 0;
  let mapNaturalW = 1400;
  let mapNaturalH = 1060;

  function applyMapTransform() {
    mapStage.style.transform = `translate(${panX}px, ${panY}px) scale(${mapScale})`;
    const pct = Math.round((mapScale / baseScale) * 100);
    zoomReadout.textContent = `${pct}%`;
    mapBadge.textContent = `${pct}% | Scroll to Zoom (Zero-Blur Vector) | Drag to Pan`;
  }

  function fitMapToViewport() {
    const vw = mapViewport.clientWidth;
    const vh = mapViewport.clientHeight;
    if (vw <= 0 || vh <= 0) return;
    if (mapImage.naturalWidth > 0 && mapImage.naturalHeight > 0) {
      mapNaturalW = mapImage.naturalWidth;
      mapNaturalH = mapImage.naturalHeight;
    }
    baseScale = Math.min((vw - 24) / mapNaturalW, (vh - 24) / mapNaturalH);
    mapScale = baseScale;
    panX = (vw - mapNaturalW * mapScale) / 2;
    panY = (vh - mapNaturalH * mapScale) / 2;
    applyMapTransform();
  }

  function zoomAtPoint(factor, clientX, clientY) {
    const rect = mapViewport.getBoundingClientRect();
    const mx = clientX - rect.left;
    const my = clientY - rect.top;

    const minScale = baseScale * 0.85;
    const maxScale = baseScale * 12.0;
    const nextScale = Math.max(minScale, Math.min(maxScale, mapScale * factor));
    const ratio = nextScale / mapScale;

    panX = mx - (mx - panX) * ratio;
    panY = my - (my - panY) * ratio;
    mapScale = nextScale;
    applyMapTransform();
  }

  mapImage.addEventListener("load", () => {
    fitMapToViewport();
  });

  mapViewport.addEventListener("wheel", (ev) => {
    ev.preventDefault();
    const factor = ev.deltaY < 0 ? 1.18 : 1 / 1.18;
    zoomAtPoint(factor, ev.clientX, ev.clientY);
  }, { passive: false });

  mapViewport.addEventListener("dblclick", (ev) => {
    zoomAtPoint(1.6, ev.clientX, ev.clientY);
  });

  mapViewport.addEventListener("pointerdown", (ev) => {
    isDraggingMap = true;
    dragStartX = ev.clientX - panX;
    dragStartY = ev.clientY - panY;
    mapViewport.classList.add("dragging");
    mapViewport.setPointerCapture(ev.pointerId);
  });

  mapViewport.addEventListener("pointermove", (ev) => {
    if (!isDraggingMap) return;
    panX = ev.clientX - dragStartX;
    panY = ev.clientY - dragStartY;
    applyMapTransform();
  });

  mapViewport.addEventListener("pointerup", (ev) => {
    isDraggingMap = false;
    mapViewport.classList.remove("dragging");
    try { mapViewport.releasePointerCapture(ev.pointerId); } catch (_) {}
  });

  btnZoomIn.addEventListener("click", () => {
    const r = mapViewport.getBoundingClientRect();
    zoomAtPoint(1.3, r.left + r.width / 2, r.top + r.height / 2);
  });

  btnZoomOut.addEventListener("click", () => {
    const r = mapViewport.getBoundingClientRect();
    zoomAtPoint(1 / 1.3, r.left + r.width / 2, r.top + r.height / 2);
  });

  btnZoomReset.addEventListener("click", fitMapToViewport);

  btnMapFull.addEventListener("click", () => {
    const full = appShell.classList.toggle("full-map");
    btnMapFull.textContent = full ? "Exit Full Screen" : "Full Screen";
    requestAnimationFrame(() => fitMapToViewport());
  });

  window.addEventListener("resize", () => {
    if (document.getElementById("page-map").classList.contains("active")) {
      fitMapToViewport();
    }
  });

  // =========================================================================
  // PAGE 4: GRAPH EDGES (ADJACENCY LIST INSPECTOR)
  // =========================================================================
  const graphPillsEl    = document.getElementById("graphPills");
  const graphListEl     = document.getElementById("graphList");
  const graphSearchEl   = document.getElementById("graphSearch");
  const graphShownCount = document.getElementById("graphShownCount");

  function renderGraphPage() {
    renderLinePills(graphPillsEl, activeGraphFilter, (key) => {
      activeGraphFilter = key;
      renderGraphPage();
    });

    const query = graphSearchEl.value.trim().toLowerCase();
    const filtered = metro.stations.filter((st) => {
      if (query && !st.name.toLowerCase().includes(query)) return false;
      if (activeGraphFilter !== "ALL") {
        return st.edges.some((e) => e.line === activeGraphFilter);
      }
      return true;
    });

    graphShownCount.textContent = `STATION VERTEX (${filtered.length} SHOWN)`;

    const frag = document.createDocumentFragment();
    for (const st of filtered) {
      const row = document.createElement("div");
      row.className = "graph-row";

      const vCol = document.createElement("div");
      vCol.className = "vertex-label";
      vCol.innerHTML = `<span class="vertex-id">[${String(st.id + 1).padStart(3, "0")}]</span>${escapeHtml(st.name)}`;

      const eCol = document.createElement("div");
      eCol.className = "edges-wrap";

      const edgesToShow = activeGraphFilter === "ALL"
        ? st.edges
        : st.edges.filter((e) => e.line === activeGraphFilter);

      for (const e of edgesToShow) {
        const lm = getLineMeta(e.line);
        const chip = document.createElement("span");
        chip.className = "edge-chip";
        chip.style.background = lm.soft;
        chip.style.color = lm.text;
        chip.style.borderColor = lm.border;
        chip.innerHTML = `<span class="edge-dot" style="background:${lm.color}"></span>${escapeHtml(metro.stations[e.dest].name)} (${e.distance.toFixed(1)} km · ${e.time}m)`;
        eCol.appendChild(chip);
      }

      row.appendChild(vCol);
      row.appendChild(eCol);
      frag.appendChild(row);
    }

    graphListEl.innerHTML = "";
    graphListEl.appendChild(frag);
  }

  graphSearchEl.addEventListener("input", renderGraphPage);
  renderGraphPage();

  // Pre-fill sensible defaults (but DO NOT auto-search until Find Route is clicked!)
  setOriginByName("Kashmere Gate");
  setDestByName("Noida City Centre");
})();
