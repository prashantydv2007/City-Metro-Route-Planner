#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
#include "graph.h"

// Binary record for saving/loading connections
struct EdgeFileRecord {
    int u;
    int v;
    char line[20];
    float distance;
    int time;
};

// ----------------- Queue Operations -----------------

void initQueue(struct Queue* q) {
    q->front = 0;
    q->rear = -1;
}

int isQueueEmpty(struct Queue* q) {
    return q->front > q->rear;
}

void enqueue(struct Queue* q, int value) {
    if (q->rear < MAX - 1) {
        q->rear++;
        q->items[q->rear] = value;
    }
}

int dequeue(struct Queue* q) {
    if (isQueueEmpty(q)) {
        return -1;
    }
    int value = q->items[q->front];
    q->front++;
    return value;
}

// ----------------- Stack Operations -----------------

void initStack(struct Stack* s) {
    s->top = -1;
}

int isStackEmpty(struct Stack* s) {
    return s->top == -1;
}

void push(struct Stack* s, int value) {
    if (s->top < MAX - 1) {
        s->top++;
        s->items[s->top] = value;
    }
}

int pop(struct Stack* s) {
    if (isStackEmpty(s)) {
        return -1;
    }
    int value = s->items[s->top];
    s->top--;
    return value;
}

// ----------------- Helper Functions -----------------

static int compareStrings(const char* s1, const char* s2) {
    int i = 0;
    while (s1[i] != '\0' && s2[i] != '\0') {
        if (tolower((unsigned char)s1[i]) != tolower((unsigned char)s2[i])) {
            return 0;
        }
        i++;
    }
    return (s1[i] == '\0' && s2[i] == '\0');
}

static struct Node* getEdge(struct Graph* g, int u, int v) {
    struct Node* temp = g->stations[u].head;
    while (temp != NULL) {
        if (temp->dest == v) {
            return temp;
        }
        temp = temp->next;
    }
    return NULL;
}

// ----------------- Fare Calculation -----------------

// Delhi Metro (DMRC) standard distance-based fare chart
int calculateFare(float distanceKm) {
    if (distanceKm <= 2.0f) {
        return 10;
    } else if (distanceKm <= 5.0f) {
        return 20;
    } else if (distanceKm <= 12.0f) {
        return 30;
    } else if (distanceKm <= 21.0f) {
        return 40;
    } else if (distanceKm <= 32.0f) {
        return 50;
    } else {
        return 60;
    }
}

// ----------------- Train Heading & Fork Detection -----------------

// Traces forward along the line to find the terminus station (signboard heading)
int findTerminalStation(struct Graph* g, int from, int to, const char* line) {
    int visited[MAX] = {0};
    int prev = from;
    int curr = to;
    visited[from] = 1;
    visited[to] = 1;

    while (1) {
        struct Node* temp = g->stations[curr].head;
        int next = -1;
        while (temp != NULL) {
            if (temp->dest != prev && !visited[temp->dest] && strcmp(temp->line, line) == 0) {
                next = temp->dest;
                break;
            }
            temp = temp->next;
        }
        if (next == -1) {
            return curr; // Reached end of the line or closed loop
        }
        visited[next] = 1;
        prev = curr;
        curr = next;
    }
}

// Counts total connections on the same line at station u (degree >= 3 means track forks!)
static int getLineDegree(struct Graph* g, int u, const char* line) {
    int count = 0;
    struct Node* temp = g->stations[u].head;
    while (temp != NULL) {
        if (strcmp(temp->line, line) == 0) {
            count++;
        }
        temp = temp->next;
    }
    return count;
}

// ----------------- Graph Operations -----------------

void initGraph(struct Graph* g) {
    g->numStations = 0;
    for (int i = 0; i < MAX; i++) {
        g->stations[i].name[0] = '\0';
        g->stations[i].head = NULL;
    }
}

void freeGraph(struct Graph* g) {
    for (int i = 0; i < g->numStations; i++) {
        struct Node* curr = g->stations[i].head;
        while (curr != NULL) {
            struct Node* temp = curr;
            curr = curr->next;
            free(temp);
        }
        g->stations[i].head = NULL;
    }
    g->numStations = 0;
}

int addStation(struct Graph* g, const char* name) {
    if (g->numStations >= MAX) {
        return -1;
    }
    int index = g->numStations;
    strcpy(g->stations[index].name, name);
    g->stations[index].head = NULL;
    g->numStations++;
    return index;
}

static void insertEdge(struct Graph* g, int u, int v, const char* line, float dist, int time) {
    struct Node* newNode = (struct Node*)malloc(sizeof(struct Node));
    newNode->dest = v;
    strcpy(newNode->line, line);
    newNode->distance = dist;
    newNode->time = time;
    newNode->next = NULL;

    if (g->stations[u].head == NULL) {
        g->stations[u].head = newNode;
    } else {
        struct Node* temp = g->stations[u].head;
        while (temp->next != NULL) {
            temp = temp->next;
        }
        temp->next = newNode;
    }
}

void addConnection(struct Graph* g, int u, int v, const char* line, float dist, int time) {
    if (u < 0 || u >= g->numStations || v < 0 || v >= g->numStations || u == v) {
        return;
    }
    insertEdge(g, u, v, line, dist, time);
    insertEdge(g, v, u, line, dist, time);
}

int getStationIndex(struct Graph* g, const char* name) {
    if (name == NULL || name[0] == '\0') {
        return -1;
    }

    int isNumber = 1;
    for (int i = 0; name[i] != '\0'; i++) {
        if (!isdigit((unsigned char)name[i])) {
            isNumber = 0;
            break;
        }
    }
    if (isNumber) {
        int idx = atoi(name) - 1;
        if (idx >= 0 && idx < g->numStations) {
            return idx;
        }
        return -1;
    }

    for (int i = 0; i < g->numStations; i++) {
        if (compareStrings(g->stations[i].name, name)) {
            return i;
        }
    }
    return -1;
}

// ----------------- File Handling -----------------

int loadDataFromFile(struct Graph* g, const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        return 0;
    }

    freeGraph(g);
    initGraph(g);

    char buffer[120];
    int stationCount = 0;

    while (fgets(buffer, sizeof(buffer), fp)) {
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\r') {
            continue;
        }
        if (sscanf(buffer, "%d", &stationCount) == 1) {
            break;
        }
    }

    int count = 0;
    while (count < stationCount && fgets(buffer, sizeof(buffer), fp)) {
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\r') {
            continue;
        }
        int len = (int)strlen(buffer);
        while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
            buffer[len - 1] = '\0';
            len--;
        }
        addStation(g, buffer);
        count++;
    }

    int edgeCount = 0;
    while (fgets(buffer, sizeof(buffer), fp)) {
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\r') {
            continue;
        }
        if (sscanf(buffer, "%d", &edgeCount) == 1) {
            break;
        }
    }

    int edgesRead = 0;
    while (edgesRead < edgeCount && fgets(buffer, sizeof(buffer), fp)) {
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\r') {
            continue;
        }
        int u = 0, v = 0, t = 0;
        char line[20];
        float d = 0.0f;
        if (sscanf(buffer, "%d %d %s %f %d", &u, &v, line, &d, &t) == 5) {
            addConnection(g, u, v, line, d, t);
            edgesRead++;
        }
    }

    fclose(fp);
    return 1;
}

int saveToBinaryFile(struct Graph* g, const char* filename) {
    FILE* fp = fopen(filename, "wb");
    if (fp == NULL) {
        return 0;
    }

    fwrite(&g->numStations, sizeof(int), 1, fp);
    for (int i = 0; i < g->numStations; i++) {
        fwrite(g->stations[i].name, sizeof(char), 50, fp);
    }

    int edgeCount = 0;
    for (int i = 0; i < g->numStations; i++) {
        struct Node* temp = g->stations[i].head;
        while (temp != NULL) {
            if (i < temp->dest) {
                edgeCount++;
            }
            temp = temp->next;
        }
    }
    fwrite(&edgeCount, sizeof(int), 1, fp);

    for (int i = 0; i < g->numStations; i++) {
        struct Node* temp = g->stations[i].head;
        while (temp != NULL) {
            if (i < temp->dest) {
                struct EdgeFileRecord rec;
                rec.u = i;
                rec.v = temp->dest;
                strcpy(rec.line, temp->line);
                rec.distance = temp->distance;
                rec.time = temp->time;
                fwrite(&rec, sizeof(struct EdgeFileRecord), 1, fp);
            }
            temp = temp->next;
        }
    }

    fclose(fp);
    return 1;
}

// ----------------- Report Generation (Shared by Console & GUI) -----------------

void getStationsReport(struct Graph* g, char* buffer, int maxLen) {
    char lineBuf[256];
    snprintf(buffer, maxLen, "\r\nALL METRO STATIONS (%d)\r\n", g->numStations);
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);

    for (int i = 0; i < g->numStations; i++) {
        char lines[5][20];
        int count = 0;

        struct Node* temp = g->stations[i].head;
        while (temp != NULL) {
            int exists = 0;
            for (int j = 0; j < count; j++) {
                if (strcmp(lines[j], temp->line) == 0) {
                    exists = 1;
                    break;
                }
            }
            if (!exists && count < 5) {
                strcpy(lines[count], temp->line);
                count++;
            }
            temp = temp->next;
        }

        char allLines[60] = "";
        for (int j = 0; j < count; j++) {
            if (j > 0) {
                strcat(allLines, ", ");
            }
            strcat(allLines, lines[j]);
        }

        snprintf(lineBuf, sizeof(lineBuf), "%2d. %-22s [%s]\r\n", i + 1, g->stations[i].name, allLines);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
    }
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
}

void getConnectionsReport(struct Graph* g, char* buffer, int maxLen) {
    char lineBuf[128];
    snprintf(buffer, maxLen, "\r\nMETRO CONNECTIONS (Adjacency List)\r\n");
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);

    for (int i = 0; i < g->numStations; i++) {
        snprintf(lineBuf, sizeof(lineBuf), "%s:\r\n", g->stations[i].name);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);

        struct Node* temp = g->stations[i].head;
        if (temp == NULL) {
            strncat(buffer, "  -> (no connections)\r\n", maxLen - strlen(buffer) - 1);
        }
        while (temp != NULL) {
            snprintf(lineBuf, sizeof(lineBuf), "  -> %-20s (%s | %.1f km | %d min)\r\n",
                     g->stations[temp->dest].name, temp->line, temp->distance, temp->time);
            strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
            temp = temp->next;
        }
    }
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
}

int openInteractiveMetroMap(char* statusBuffer, int maxLen) {
    char guiPath[1100];
    int opened = 0;

#ifdef _WIN32
    char exePath[1024];
    DWORD len = GetModuleFileNameA(NULL, exePath, sizeof(exePath) - 1);
    if (len > 0 && len < sizeof(exePath)) {
        exePath[len] = '\0';
        char* lastSlash = strrchr(exePath, '\\');
        if (lastSlash != NULL) {
            *(lastSlash + 1) = '\0';
            snprintf(guiPath, sizeof(guiPath), "%smetro_gui.exe", exePath);
        } else {
            snprintf(guiPath, sizeof(guiPath), "metro_gui.exe");
        }
    } else {
        snprintf(guiPath, sizeof(guiPath), "metro_gui.exe");
    }

    if (GetFileAttributesA(guiPath) == INVALID_FILE_ATTRIBUTES) {
        snprintf(guiPath, sizeof(guiPath), "metro_gui.exe");
    }

    if (GetFileAttributesA(guiPath) != INVALID_FILE_ATTRIBUTES) {
        HINSTANCE res = ShellExecuteA(NULL, "open", guiPath, "--map", NULL, SW_SHOWNORMAL);
        if ((INT_PTR)res > 32) {
            opened = 1;
        }
    }
#endif

    if (statusBuffer != NULL && maxLen > 0) {
        if (opened) {
            snprintf(statusBuffer, maxLen,
                "\r\n======================================================================\r\n"
                "           OPENED HD DELHI METRO MAP IN APPLICATION WINDOW            \r\n"
                "======================================================================\r\n\r\n"
                " The built-in HD Delhi Metro Map Viewer has opened inside the app!\r\n"
                " Controls: Mouse Wheel / [Zoom +] / [Zoom -] to zoom (Zero Blur),\r\n"
                "           Click & Drag to pan, Double-Click to zoom in.\r\n"
                "======================================================================\r\n");
        } else {
            snprintf(statusBuffer, maxLen,
                "\r\nError: Could not launch metro_gui.exe to display the HD Metro Map.\r\n"
                "Please ensure metro_gui.exe and delhi_metro_map.png are in the project folder.\r\n");
        }
    }
    return opened;
}

static int getLineCode(const char* line) {
    if (strcmp(line, "Red") == 0)     return 0;
    if (strcmp(line, "Yellow") == 0)  return 1;
    if (strcmp(line, "Blue") == 0)    return 2;
    if (strcmp(line, "Green") == 0)   return 3;
    if (strcmp(line, "Violet") == 0)  return 4;
    if (strcmp(line, "Pink") == 0)    return 5;
    if (strcmp(line, "Magenta") == 0) return 6;
    if (strcmp(line, "Grey") == 0)    return 7;
    if (strcmp(line, "Orange") == 0)  return 8;
    if (strcmp(line, "Rapid") == 0)   return 9;
    if (strcmp(line, "Aqua") == 0)    return 10;
    return 11;
}

void getRouteReportWithMode(struct Graph* g, int start, int dest, int preferMinInterchange,
                            char* buffer, int maxLen, struct RouteSummary* outSummary) {
    char lineBuf[384];

    if (outSummary != NULL) {
        memset(outSummary, 0, sizeof(struct RouteSummary));
        snprintf(outSummary->modeLabel, sizeof(outSummary->modeLabel), "%s",
                 preferMinInterchange ? "Minimum Interchange" : "Shortest Route (BFS)");
    }

    snprintf(buffer, maxLen,
             "Route Mode       : %s\r\n"
             "Starting Station : %s\r\n"
             "Destination      : %s\r\n\r\n",
             preferMinInterchange ? "Minimum Interchange" : "Shortest Route (Fewest Stops - BFS)",
             g->stations[start].name,
             g->stations[dest].name);

    if (start == dest) {
        if (outSummary != NULL) {
            outSummary->found = 1;
        }
        strncat(buffer, "Route found!\r\n\r\nSHORTEST ROUTE:\r\n", maxLen - strlen(buffer) - 1);
        snprintf(lineBuf, sizeof(lineBuf), "1. %s\r\n", g->stations[start].name);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
        strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
        strncat(buffer, "Total Stops  : 0\r\nTotal Dist.  : 0.0 km\r\nEst. Time    : 0 min\r\nTotal Fare   : Rs 0\r\nInterchanges : 0\r\n", maxLen - strlen(buffer) - 1);
        strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
        return;
    }

    int path[MAX];
    int pathLen = 0;
    int found = 0;

    if (!preferMinInterchange) {
        // Standard BFS for fewest stops
        int visited[MAX] = {0};
        int parent[MAX];
        for (int i = 0; i < MAX; i++) {
            parent[i] = -1;
        }

        struct Queue q;
        initQueue(&q);

        visited[start] = 1;
        enqueue(&q, start);

        while (!isQueueEmpty(&q)) {
            int curr = dequeue(&q);

            if (curr == dest) {
                found = 1;
                break;
            }

            struct Node* temp = g->stations[curr].head;
            while (temp != NULL) {
                int nextStation = temp->dest;
                if (!visited[nextStation]) {
                    visited[nextStation] = 1;
                    parent[nextStation] = curr;
                    enqueue(&q, nextStation);
                }
                temp = temp->next;
            }
        }

        if (found) {
            struct Stack s;
            initStack(&s);
            int curr = dest;
            while (curr != -1) {
                push(&s, curr);
                curr = parent[curr];
            }
            while (!isStackEmpty(&s)) {
                path[pathLen++] = pop(&s);
            }
        }
    } else {
        // State-space Dijkstra minimizing (interchanges * 1000 + stops)
        // State = (station * 13 + lineState), where lineState 12 = start (no line yet)
        const int INF = 100000000;
        const int NUM_L = 13;
        static int distCost[MAX * 13];
        static int used[MAX * 13];
        static int prevState[MAX * 13];
        int totalStates = g->numStations * NUM_L;

        for (int i = 0; i < totalStates; i++) {
            distCost[i] = INF;
            used[i] = 0;
            prevState[i] = -1;
        }

        int startState = start * NUM_L + 12;
        distCost[startState] = 0;

        for (int iter = 0; iter < totalStates; iter++) {
            int u = -1;
            int best = INF;
            for (int i = 0; i < totalStates; i++) {
                if (!used[i] && distCost[i] < best) {
                    best = distCost[i];
                    u = i;
                }
            }
            if (u == -1) break;
            used[u] = 1;

            int uStation = u / NUM_L;
            if (uStation == dest) break;
            int uLine = u % NUM_L;

            struct Node* temp = g->stations[uStation].head;
            while (temp != NULL) {
                int vStation = temp->dest;
                int eLine = getLineCode(temp->line);
                int vState = vStation * NUM_L + eLine;
                int penalty = (uLine == 12 || uLine == eLine) ? 0 : 1000;
                int newCost = distCost[u] + penalty + 1;
                if (newCost < distCost[vState]) {
                    distCost[vState] = newCost;
                    prevState[vState] = u;
                }
                temp = temp->next;
            }
        }

        int bestDestState = -1;
        int bestDestCost = INF;
        for (int l = 0; l < 12; l++) {
            int st = dest * NUM_L + l;
            if (distCost[st] < bestDestCost) {
                bestDestCost = distCost[st];
                bestDestState = st;
            }
        }

        if (bestDestState != -1) {
            found = 1;
            struct Stack s;
            initStack(&s);
            int curState = bestDestState;
            while (curState != -1) {
                push(&s, curState / NUM_L);
                curState = prevState[curState];
            }
            while (!isStackEmpty(&s)) {
                path[pathLen++] = pop(&s);
            }
        }
    }

    if (!found) {
        snprintf(lineBuf, sizeof(lineBuf), "No route found between %s and %s.\r\n",
                 g->stations[start].name, g->stations[dest].name);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
        strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
        return;
    }

    float totalDist = 0.0f;
    int totalTime = 0;
    struct Node* edges[MAX];

    for (int i = 0; i < pathLen - 1; i++) {
        edges[i] = getEdge(g, path[i], path[i + 1]);
        if (edges[i] != NULL) {
            totalDist += edges[i]->distance;
            totalTime += edges[i]->time;
        }
    }

    int fare = calculateFare(totalDist);

    strncat(buffer, "STEP-BY-STEP JOURNEY ITINERARY:\r\n", maxLen - strlen(buffer) - 1);
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);

    int interchanges[MAX];
    int numInterchanges = 0;

    for (int i = 0; i < pathLen; i++) {
        snprintf(lineBuf, sizeof(lineBuf), "%d. %-22s", i + 1, g->stations[path[i]].name);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);

        // Interchange detection: line changes at this station
        if (i > 0 && i < pathLen - 1) {
            if (edges[i - 1] != NULL && edges[i] != NULL) {
                if (strcmp(edges[i - 1]->line, edges[i]->line) != 0) {
                    snprintf(lineBuf, sizeof(lineBuf), "  [Interchange: %s -> %s]",
                             edges[i - 1]->line, edges[i]->line);
                    strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
                    interchanges[numInterchanges] = path[i];
                    numInterchanges++;
                }
            }
        }
        strncat(buffer, "\r\n", maxLen - strlen(buffer) - 1);

        // Track hop guidance + Platform Direction & Branch Warnings
        if (i < pathLen - 1 && edges[i] != NULL) {
            int lineDegree = getLineDegree(g, path[i], edges[i]->line);
            int terminus = findTerminalStation(g, path[i], path[i + 1], edges[i]->line);

            // Display train boarding instruction
            snprintf(lineBuf, sizeof(lineBuf),
                     "   -> %s Line [Board train: Towards %s] (%.1f km, %d min)\r\n",
                     edges[i]->line,
                     g->stations[terminus].name,
                     edges[i]->distance,
                     edges[i]->time);
            strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);

            // Track split / fork alert (at stations like Yamuna Bank where degree on line >= 3)
            if (lineDegree >= 3) {
                snprintf(lineBuf, sizeof(lineBuf),
                         "      *** [FORK ALERT] Track splits at %s into multiple branches! ***\r\n"
                         "      -> Check LED display on the front of incoming train before boarding:\r\n"
                         "         Ensure train is marked \"Towards %s\"\r\n",
                         g->stations[path[i]].name,
                         g->stations[terminus].name);
                strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
            }
        }
    }

    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);
    snprintf(lineBuf, sizeof(lineBuf),
             "Total Stops  : %d\r\nTotal Dist.  : %.1f km\r\nEst. Time    : %d min\r\nTotal Fare   : Rs %d\r\n",
             pathLen - 1, totalDist, totalTime, fare);
    strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);

    if (numInterchanges == 0) {
        strncat(buffer, "Interchanges : 0\r\n", maxLen - strlen(buffer) - 1);
    } else {
        snprintf(lineBuf, sizeof(lineBuf), "Interchanges : %d (", numInterchanges);
        strncat(buffer, lineBuf, maxLen - strlen(buffer) - 1);
        for (int i = 0; i < numInterchanges; i++) {
            if (i > 0) {
                strncat(buffer, ", ", maxLen - strlen(buffer) - 1);
            }
            strncat(buffer, g->stations[interchanges[i]].name, maxLen - strlen(buffer) - 1);
        }
        strncat(buffer, ")\r\n", maxLen - strlen(buffer) - 1);
    }
    strncat(buffer, "--------------------------------------------------\r\n", maxLen - strlen(buffer) - 1);

    if (outSummary != NULL) {
        outSummary->found = 1;
        outSummary->totalStops = pathLen - 1;
        outSummary->totalDistanceKm = totalDist;
        outSummary->totalTimeMin = totalTime;
        outSummary->totalFareRs = fare;
        outSummary->numInterchanges = numInterchanges;
    }
}

void getRouteBFSReport(struct Graph* g, int start, int dest, char* buffer, int maxLen) {
    getRouteReportWithMode(g, start, dest, 0, buffer, maxLen, NULL);
}

void computeRouteDetail(struct Graph* g, int start, int dest, int preferMinInterchange,
                        struct RouteDetail* outDetail) {
    if (outDetail == NULL) return;
    memset(outDetail, 0, sizeof(struct RouteDetail));
    outDetail->preferMinInterchange = preferMinInterchange;

    if (start < 0 || start >= g->numStations || dest < 0 || dest >= g->numStations) {
        return;
    }

    if (start == dest) {
        outDetail->found = 1;
        outDetail->numSteps = 1;
        outDetail->steps[0].stationId = start;
        strncpy(outDetail->steps[0].stationName, g->stations[start].name, 49);
        return;
    }

    int path[MAX];
    int pathLen = 0;
    int found = 0;

    if (!preferMinInterchange) {
        int visited[MAX] = {0};
        int parent[MAX];
        for (int i = 0; i < MAX; i++) parent[i] = -1;

        struct Queue q;
        initQueue(&q);
        visited[start] = 1;
        enqueue(&q, start);

        while (!isQueueEmpty(&q)) {
            int curr = dequeue(&q);
            if (curr == dest) {
                found = 1;
                break;
            }
            struct Node* temp = g->stations[curr].head;
            while (temp != NULL) {
                if (!visited[temp->dest]) {
                    visited[temp->dest] = 1;
                    parent[temp->dest] = curr;
                    enqueue(&q, temp->dest);
                }
                temp = temp->next;
            }
        }

        if (found) {
            struct Stack s;
            initStack(&s);
            int curr = dest;
            while (curr != -1) {
                push(&s, curr);
                curr = parent[curr];
            }
            while (!isStackEmpty(&s)) {
                path[pathLen++] = pop(&s);
            }
        }
    } else {
        const int INF = 100000000;
        const int NUM_L = 13;
        static int distCost[MAX * 13];
        static int used[MAX * 13];
        static int prevState[MAX * 13];
        int totalStates = g->numStations * NUM_L;

        for (int i = 0; i < totalStates; i++) {
            distCost[i] = INF;
            used[i] = 0;
            prevState[i] = -1;
        }

        distCost[start * NUM_L + 12] = 0;

        for (int iter = 0; iter < totalStates; iter++) {
            int u = -1, best = INF;
            for (int i = 0; i < totalStates; i++) {
                if (!used[i] && distCost[i] < best) {
                    best = distCost[i];
                    u = i;
                }
            }
            if (u == -1) break;
            used[u] = 1;

            int uStation = u / NUM_L;
            if (uStation == dest) break;
            int uLine = u % NUM_L;
            struct Node* temp = g->stations[uStation].head;
            while (temp != NULL) {
                int eLine = getLineCode(temp->line);
                int vState = temp->dest * NUM_L + eLine;
                int penalty = (uLine == 12 || uLine == eLine) ? 0 : 1000;
                int newCost = distCost[u] + penalty + 1;
                if (newCost < distCost[vState]) {
                    distCost[vState] = newCost;
                    prevState[vState] = u;
                }
                temp = temp->next;
            }
        }

        int bestDestState = -1, bestDestCost = INF;
        for (int l = 0; l < 12; l++) {
            int st = dest * NUM_L + l;
            if (distCost[st] < bestDestCost) {
                bestDestCost = distCost[st];
                bestDestState = st;
            }
        }

        if (bestDestState != -1) {
            found = 1;
            struct Stack s;
            initStack(&s);
            int curState = bestDestState;
            while (curState != -1) {
                push(&s, curState / NUM_L);
                curState = prevState[curState];
            }
            while (!isStackEmpty(&s)) {
                path[pathLen++] = pop(&s);
            }
        }
    }

    if (!found) return;

    struct Node* edges[MAX];
    float totalDist = 0.0f;
    int totalTime = 0;
    for (int i = 0; i < pathLen - 1; i++) {
        edges[i] = getEdge(g, path[i], path[i + 1]);
        if (edges[i] != NULL) {
            totalDist += edges[i]->distance;
            totalTime += edges[i]->time;
        }
    }

    outDetail->found = 1;
    outDetail->numSteps = pathLen;
    outDetail->totalStops = pathLen - 1;
    outDetail->totalDistanceKm = totalDist;
    outDetail->totalTimeMin = totalTime;
    outDetail->totalFareRs = calculateFare(totalDist);

    int numInterchanges = 0;
    for (int i = 0; i < pathLen; i++) {
        struct RouteStep* st = &outDetail->steps[i];
        st->stationId = path[i];
        strncpy(st->stationName, g->stations[path[i]].name, 63);
        st->stationName[63] = '\0';

        if (i > 0 && i < pathLen - 1 && edges[i - 1] != NULL && edges[i] != NULL) {
            if (strcmp(edges[i - 1]->line, edges[i]->line) != 0) {
                st->isInterchange = 1;
                strncpy(st->prevLine, edges[i - 1]->line, 19);
                numInterchanges++;
            }
        }

        if (i < pathLen - 1 && edges[i] != NULL) {
            strncpy(st->outLine, edges[i]->line, 19);
            st->outDistKm = edges[i]->distance;
            st->outTimeMin = edges[i]->time;
            int terminus = findTerminalStation(g, path[i], path[i + 1], edges[i]->line);
            strncpy(st->boardTowards, g->stations[terminus].name, 63);
            st->boardTowards[63] = '\0';
            if (getLineDegree(g, path[i], edges[i]->line) >= 3) {
                st->isForkStation = 1;
            }
        }
    }
    outDetail->numInterchanges = numInterchanges;
}

// ----------------- Console Display Wrappers -----------------

void displayStations(struct Graph* g) {
    static char report[24576];
    getStationsReport(g, report, sizeof(report));
    printf("%s", report);
}

void displayConnections(struct Graph* g) {
    static char report[65536];
    getConnectionsReport(g, report, sizeof(report));
    printf("%s", report);
}

void displayMap(void) {
    char report[2048];
    openInteractiveMetroMap(report, sizeof(report));
    printf("%s", report);
}

void findRouteBFS(struct Graph* g, int start, int dest) {
    static char report[24576];
    getRouteBFSReport(g, start, dest, report, sizeof(report));
    printf("%s", report);
}
