#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "graph.h"

// Simple helper to read a line from stdin
void readString(char* str, int size) {
    if (fgets(str, size, stdin) == NULL) {
        return;
    }

    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r' || isspace((unsigned char)str[len - 1]))) {
        str[len - 1] = '\0';
        len--;
    }

    int start = 0;
    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }
    if (start > 0) {
        int i = 0;
        while (str[start + i] != '\0') {
            str[i] = str[start + i];
            i++;
        }
        str[i] = '\0';
    }
}

void printHeader(void) {
    printf("\n==================================================\n");
    printf("             CITY METRO ROUTE PLANNER\n");
    printf("       Find your route with the fewest stops\n");
    printf("==================================================\n");
}

void printMenu(void) {
    printf("\nMAIN MENU\n");
    printf("1. View All Metro Stations\n");
    printf("2. View Metro Connections\n");
    printf("3. View Delhi Metro Map\n");
    printf("4. Find Shortest Route\n");
    printf("5. Exit\n");
    printf("\nEnter your choice: ");
}

void handleFindRoute(struct Graph* g) {
    char startInput[50];
    char destInput[50];

    printf("\n--------------------------------------------------\n");
    printf("FIND SHORTEST ROUTE\n");
    printf("--------------------------------------------------\n");

    printf("Starting Station (name or 1-%d): ", g->numStations);
    readString(startInput, sizeof(startInput));
    if (startInput[0] == '\0') {
        printf("Station name cannot be empty.\n");
        return;
    }

    int start = getStationIndex(g, startInput);
    if (start == -1) {
        printf("Station \"%s\" not found! Please check option 1 for station list.\n", startInput);
        return;
    }

    printf("Destination      (name or 1-%d): ", g->numStations);
    readString(destInput, sizeof(destInput));
    if (destInput[0] == '\0') {
        printf("Station name cannot be empty.\n");
        return;
    }

    int dest = getStationIndex(g, destInput);
    if (dest == -1) {
        printf("Station \"%s\" not found! Please check option 1 for station list.\n", destInput);
        return;
    }

    findRouteBFS(g, start, dest);
}

int main(void) {
    struct Graph metro;
    initGraph(&metro);

    if (loadDataFromFile(&metro, "metro_data.txt")) {
        saveToBinaryFile(&metro, "metro_data.bin");
    } else {
        printf("Error: Could not open metro_data.txt!\n");
        return 1;
    }

    printHeader();

    char choiceBuf[20];
    int choice = 0;

    while (choice != 5) {
        printMenu();
        readString(choiceBuf, sizeof(choiceBuf));

        if (feof(stdin)) {
            break;
        }

        choice = atoi(choiceBuf);

        switch (choice) {
            case 1:
                displayStations(&metro);
                break;
            case 2:
                displayConnections(&metro);
                break;
            case 3:
                displayMap();
                break;
            case 4:
                handleFindRoute(&metro);
                break;
            case 5:
                printf("\nExiting program. Thank you!\n\n");
                break;
            default:
                printf("\nInvalid choice! Please select an option between 1 and 5.\n");
                break;
        }
    }

    freeGraph(&metro);
    return 0;
}
