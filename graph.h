#ifndef GRAPH_H
#define GRAPH_H

#define MAX 320

// Structure for adjacency list node (represents a track connection)
struct Node {
    int dest;                  // index of destination station
    char line[20];             // metro line name (Red, Yellow, Blue, Green, Violet, Pink, Magenta, Grey, Orange, Rapid, Aqua)
    float distance;            // distance in km
    int time;                  // time in minutes
    struct Node* next;         // pointer to next connection
};

// Structure for a metro station (vertex)
struct Station {
    char name[64];
    struct Node* head;
};

// Graph structure containing all stations
struct Graph {
    int numStations;
    struct Station stations[MAX];
};

// Queue for BFS traversal
struct Queue {
    int items[MAX];
    int front;
    int rear;
};

// Stack to reverse the route after BFS
struct Stack {
    int items[MAX];
    int top;
};

// Graph lifecycle & build functions
void initGraph(struct Graph* g);
void freeGraph(struct Graph* g);
int addStation(struct Graph* g, const char* name);
void addConnection(struct Graph* g, int u, int v, const char* line, float dist, int time);
int getStationIndex(struct Graph* g, const char* name);

// Fare and Direction helper functions
int calculateFare(float distanceKm);
int findTerminalStation(struct Graph* g, int from, int to, const char* line);

// Structured step & route result for clean separation between DSA engine and GUI
struct RouteStep {
    int stationId;
    char stationName[64];
    char outLine[20];
    float outDistKm;
    int outTimeMin;
    char boardTowards[64];
    int isInterchange;
    char prevLine[20];
    int isForkStation;
};

struct RouteDetail {
    int found;
    int numSteps;
    struct RouteStep steps[MAX];
    int totalStops;
    float totalDistanceKm;
    int totalTimeMin;
    int totalFareRs;
    int numInterchanges;
    int preferMinInterchange;
};

// Summary metrics for GUI dashboard cards (stops, km, time, fare, interchanges)
struct RouteSummary {
    int found;
    int totalStops;
    float totalDistanceKm;
    int totalTimeMin;
    int totalFareRs;
    int numInterchanges;
    char modeLabel[40];
};

// Report generation functions (shared by both Console and GUI)
void getStationsReport(struct Graph* g, char* buffer, int maxLen);
void getConnectionsReport(struct Graph* g, char* buffer, int maxLen);
int openInteractiveMetroMap(char* statusBuffer, int maxLen);
void getRouteBFSReport(struct Graph* g, int start, int dest, char* buffer, int maxLen);
void getRouteReportWithMode(struct Graph* g, int start, int dest, int preferMinInterchange,
                            char* buffer, int maxLen, struct RouteSummary* outSummary);
void computeRouteDetail(struct Graph* g, int start, int dest, int preferMinInterchange,
                        struct RouteDetail* outDetail);

// Console display functions (wrapper around report functions)
void displayStations(struct Graph* g);
void displayConnections(struct Graph* g);
void displayMap(void);
void findRouteBFS(struct Graph* g, int start, int dest);

// File handling functions
int loadDataFromFile(struct Graph* g, const char* filename);
int saveToBinaryFile(struct Graph* g, const char* filename);

#endif
