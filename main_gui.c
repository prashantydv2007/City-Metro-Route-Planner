#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "graph.h"

#define ID_COMBO_START   101
#define ID_COMBO_DEST    102
#define ID_MAP_CANVAS    206

#define MAP_MIN_ZOOM     1.0
#define MAP_MAX_ZOOM     10.0

#define NUM_LINES        11

enum NavPage {
    PAGE_ROUTE = 0,
    PAGE_LINES = 1,
    PAGE_MAP   = 2,
    PAGE_GRAPH = 3
};

enum HitId {
    HIT_NONE = 0,
    HIT_NAV_ROUTE,
    HIT_NAV_LINES,
    HIT_NAV_MAP,
    HIT_NAV_GRAPH,
    HIT_BTN_SWAP,
    HIT_MODE_BFS,
    HIT_MODE_INTERCHANGE,
    HIT_BTN_FIND,
    HIT_MAP_ZOOM_IN,
    HIT_MAP_ZOOM_OUT,
    HIT_MAP_RESET,
    HIT_MAP_FULL,
    HIT_LINE_PILL_BASE  = 100,   // 100 = All, 101..111 = Lines 0..10
    HIT_LINE_CARD_BASE  = 200,   // 200..210 = Clicking a line card in All Lines grid
    HIT_GRAPH_PILL_BASE = 300,   // 300 = All, 301..311 = Graph line filter
    HIT_STATION_BASE    = 1000   // 1000 + stationId
};

typedef struct {
    const char* key;       // Exact line string in metro_data.txt
    const char* label;     // Short pill label
    const char* title;     // Full display title
    const char* corridor;  // Corridor subtitle
    ARGB color;            // Primary line color
    ARGB softBg;           // Soft tinted background
    COLORREF textRgb;      // Dark readable text color
} LineMeta;

static const LineMeta LINES[NUM_LINES] = {
    { "Red",     "Red",      "Red Line (Line 1)",           "Shaheed Sthal <-> Rithala",            0xFFDC2626, 0xFFFEF2F2, RGB(185, 28, 28)  },
    { "Yellow",  "Yellow",   "Yellow Line (Line 2)",        "Samaypur Badli <-> HUDA City Centre",  0xFFD99B00, 0xFFFEFCE8, RGB(161, 98, 7)   },
    { "Blue",    "Blue",     "Blue Line (Lines 3 & 4)",     "Dwarka Sec 21 <-> Noida / Vaishali",   0xFF2563EB, 0xFFEFF6FF, RGB(29, 78, 216)  },
    { "Green",   "Green",    "Green Line (Line 5)",         "Inderlok / Kirti Nagar <-> Bahadurgarh",0xFF16A34A, 0xFFF0FDF4, RGB(21, 128, 61)  },
    { "Violet",  "Violet",   "Violet Line (Line 6)",        "Kashmere Gate <-> Raja Nahar Singh",   0xFF7C3AED, 0xFFF5F3FF, RGB(109, 40, 217) },
    { "Pink",    "Pink",     "Pink Line (Line 7)",          "Majlis Park <-> Shiv Vihar",           0xFFDB2777, 0xFFFDF2F8, RGB(190, 24, 93)  },
    { "Magenta", "Magenta",  "Magenta Line (Line 8)",       "Janakpuri West <-> Botanical Garden",  0xFFA21CAF, 0xFFFAF5FF, RGB(134, 25, 143) },
    { "Grey",    "Grey",     "Grey Line (Line 9)",          "Dwarka <-> Dhansa Bus Stand",          0xFF64748B, 0xFFF1F5F9, RGB(71, 85, 105)  },
    { "Orange",  "Airport",  "Airport Express (Orange)",    "New Delhi <-> Yashobhoomi Sec-25",     0xFFEA580C, 0xFFFFF7ED, RGB(194, 65, 12)  },
    { "Rapid",   "Rapid",    "Rapid Metro Gurgaon",         "Sikanderpur <-> Sector 55-56 / Cyber", 0xFF0284C7, 0xFFF0F9FF, RGB(3, 105, 161)  },
    { "Aqua",    "Aqua",     "Aqua Line (Noida Metro)",     "Noida Sec 51 <-> Depot Station",       0xFF0D9488, 0xFFF0FDFA, RGB(15, 118, 110) }
};

// Dynamic ordered station list per metro line
typedef struct {
    int ids[MAX];
    int count;
} LineStationList;

static LineStationList gLineStations[NUM_LINES];
static int gTotalUniqueEdges = 0;

// Global state
static struct Graph metro;
static struct RouteDetail gRoute;

static HWND hMainWnd = NULL;
static HWND hComboStart = NULL;
static HWND hComboDest = NULL;
static HWND hMapCanvas = NULL;
static HFONT hFontCombo = NULL;

// GDI+ state
static ULONG_PTR gGdiplusToken = 0;
static GpImage* gMapImage = NULL;
static UINT gImgW = 0;
static UINT gImgH = 0;
static int gMapLoadedAttempted = 0;

// UI state
static int gActivePage = PAGE_ROUTE;
static int gPreferMinInterchange = 0;
static int gLineFilter = -1;   // -1 = All Lines, 0..10 = specific line index
static int gGraphFilter = -1;  // -1 = All Stations, 0..10 = stations on specific line
static int gFullMapMode = 0;
static int gStartInMapMode = 0;
static int gHoverHit = HIT_NONE;

// Scroll state for each scrollable page
static int gRouteScrollY = 0, gRouteMaxScrollY = 0;
static int gLinesScrollY = 0, gLinesMaxScrollY = 0;
static int gGraphScrollY = 0, gGraphMaxScrollY = 0;
static char gToastMsg[160] = "";

// Map camera state
static double gMapZoom = 1.0;
static double gViewCenterX = 0.0;
static double gViewCenterY = 0.0;
static int gIsDragging = 0;
static POINT gDragLast = {0, 0};

// Layout rectangles
static RECT rcSidebar;
static RECT rcWorkspace;
static RECT rcNav[4];

static RECT rcSearchBar;
static RECT rcFromWrap;
static RECT rcBtnSwap;
static RECT rcToWrap;
static RECT rcModeBfs;
static RECT rcModeInt;
static RECT rcBtnFind;

static RECT rcMetricsStrip;
static RECT rcTimelineCard;

static RECT rcLinePills[NUM_LINES + 1];  // 0 = All, 1..11 = lines
static RECT rcLinesBody;
static RECT rcLineCards[NUM_LINES];
static int  gLineCardsVisible = 0;

static RECT gStationHitRects[MAX];
static int  gStationHitIds[MAX];
static int  gStationHitCount = 0;

static RECT rcMapZoomIn, rcMapZoomOut, rcMapReset, rcMapFull, rcMapFrame;

static RECT rcGraphPills[NUM_LINES + 1];
static RECT rcGraphCard;

// Forward declarations
static void ComputeLayout(int w, int h);
static void ApplyChildPositions(void);
static void SwitchPage(int page);
static void RunRouteSearch(void);

// ----------------- Line Metadata & Graph Traversal Helpers -----------------

static int FindLineMetaIndex(const char* line) {
    for (int i = 0; i < NUM_LINES; i++) {
        if (strcmp(LINES[i].key, line) == 0) return i;
    }
    return 7; // fallback Grey
}

static ARGB GetLineArgb(const char* line) {
    return LINES[FindLineMetaIndex(line)].color;
}

static ARGB GetLineSoftBgArgb(const char* line) {
    return LINES[FindLineMetaIndex(line)].softBg;
}

static COLORREF GetLineTextRgb(const char* line) {
    return LINES[FindLineMetaIndex(line)].textRgb;
}

static int StationHasLine(int stId, const char* lineKey) {
    struct Node* n = metro.stations[stId].head;
    while (n) {
        if (strcmp(n->line, lineKey) == 0) return 1;
        n = n->next;
    }
    return 0;
}

static int GetStationLineDegree(int stId, const char* lineKey) {
    int deg = 0;
    struct Node* n = metro.stations[stId].head;
    while (n) {
        if (strcmp(n->line, lineKey) == 0) deg++;
        n = n->next;
    }
    return deg;
}

static float GetEdgeDistOnLine(int u, int v, const char* lineKey) {
    struct Node* n = metro.stations[u].head;
    while (n) {
        if (n->dest == v && (lineKey == NULL || strcmp(n->line, lineKey) == 0)) {
            return n->distance;
        }
        n = n->next;
    }
    return 0.0f;
}

static int GetEdgeTimeOnLine(int u, int v, const char* lineKey) {
    struct Node* n = metro.stations[u].head;
    while (n) {
        if (n->dest == v && (lineKey == NULL || strcmp(n->line, lineKey) == 0)) {
            return n->time;
        }
        n = n->next;
    }
    return 0;
}

static void GetStationInterchangeText(int stId, char* out, int maxLen) {
    int seen[NUM_LINES] = {0};
    int count = 0;
    struct Node* n = metro.stations[stId].head;
    while (n) {
        int idx = FindLineMetaIndex(n->line);
        if (!seen[idx]) {
            seen[idx] = 1;
            count++;
        }
        n = n->next;
    }
    out[0] = '\0';
    if (count <= 1) return;
    for (int i = 0; i < NUM_LINES; i++) {
        if (seen[i]) {
            if (out[0] != '\0') strncat(out, " / ", maxLen - strlen(out) - 1);
            strncat(out, LINES[i].label, maxLen - strlen(out) - 1);
        }
    }
}

// Build ordered station lists for all 11 lines directly from the loaded Graph!
static void BuildLineStationLists(void) {
    gTotalUniqueEdges = 0;
    for (int i = 0; i < metro.numStations; i++) {
        struct Node* n = metro.stations[i].head;
        while (n) {
            if (i < n->dest) gTotalUniqueEdges++;
            n = n->next;
        }
    }

    for (int l = 0; l < NUM_LINES; l++) {
        const char* key = LINES[l].key;
        gLineStations[l].count = 0;

        // Find best starting endpoint (first station with degree == 1 on this line)
        int start = -1;
        for (int i = 0; i < metro.numStations; i++) {
            if (GetStationLineDegree(i, key) == 1) {
                start = i;
                break;
            }
        }
        if (start == -1) {
            for (int i = 0; i < metro.numStations; i++) {
                if (StationHasLine(i, key)) { start = i; break; }
            }
        }
        if (start == -1) continue;

        // Iterative DFS walk along this line so trunk stays contiguous and branches follow cleanly
        int visited[MAX] = {0};
        int stack[MAX];
        int top = 0;
        stack[top++] = start;

        while (top > 0) {
            int curr = stack[--top];
            if (visited[curr]) continue;
            visited[curr] = 1;
            if (gLineStations[l].count < MAX) {
                gLineStations[l].ids[gLineStations[l].count++] = curr;
            }

            // Collect neighbors on this line and push in reverse so first neighbor is explored first
            int nbrs[16];
            int nCnt = 0;
            struct Node* e = metro.stations[curr].head;
            while (e) {
                if (strcmp(e->line, key) == 0 && !visited[e->dest] && nCnt < 16) {
                    nbrs[nCnt++] = e->dest;
                }
                e = e->next;
            }
            for (int k = nCnt - 1; k >= 0; k--) {
                if (top < MAX) stack[top++] = nbrs[k];
            }
        }

        // Catch any disconnected station on same line just in case
        for (int i = 0; i < metro.numStations; i++) {
            if (StationHasLine(i, key) && !visited[i]) {
                visited[i] = 1;
                if (gLineStations[l].count < MAX) {
                    gLineStations[l].ids[gLineStations[l].count++] = i;
                }
            }
        }
    }
}

// ComboBox helpers (sorted A-Z via CBS_SORT + exact stationId in ItemData)
static int GetSelectedStationId(HWND hCombo) {
    int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
    if (sel == CB_ERR) return -1;
    return (int)SendMessage(hCombo, CB_GETITEMDATA, (WPARAM)sel, 0);
}

static void SelectStationById(HWND hCombo, int stId) {
    int count = (int)SendMessage(hCombo, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        if ((int)SendMessage(hCombo, CB_GETITEMDATA, (WPARAM)i, 0) == stId) {
            SendMessage(hCombo, CB_SETCURSEL, (WPARAM)i, 0);
            return;
        }
    }
}

// ----------------- GDI+ Primitive Helpers -----------------

static void AddRoundedPath(GpPath* path, REAL x, REAL y, REAL w, REAL h, REAL r) {
    REAL d = r * 2.0f;
    if (d > w) d = w;
    if (d > h) d = h;
    GdipAddPathArc(path, x, y, d, d, 180.0f, 90.0f);
    GdipAddPathArc(path, x + w - d, y, d, d, 270.0f, 90.0f);
    GdipAddPathArc(path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    GdipAddPathArc(path, x, y + h - d, d, d, 90.0f, 90.0f);
    GdipClosePathFigure(path);
}

static void FillRoundRect(GpGraphics* g, REAL x, REAL y, REAL w, REAL h, REAL r, ARGB col) {
    GpPath* p = NULL;
    GpSolidFill* b = NULL;
    if (GdipCreatePath(FillModeAlternate, &p) == Ok) {
        AddRoundedPath(p, x, y, w, h, r);
        if (GdipCreateSolidFill(col, &b) == Ok) {
            GdipFillPath(g, (GpBrush*)b, p);
            GdipDeleteBrush((GpBrush*)b);
        }
        GdipDeletePath(p);
    }
}

static void StrokeRoundRect(GpGraphics* g, REAL x, REAL y, REAL w, REAL h, REAL r, ARGB col, REAL penW) {
    GpPath* p = NULL;
    GpPen* pen = NULL;
    if (GdipCreatePath(FillModeAlternate, &p) == Ok) {
        AddRoundedPath(p, x, y, w, h, r);
        if (GdipCreatePen1(col, penW, UnitPixel, &pen) == Ok) {
            GdipDrawPath(g, pen, p);
            GdipDeletePen(pen);
        }
        GdipDeletePath(p);
    }
}

static void FillCircle(GpGraphics* g, REAL cx, REAL cy, REAL r, ARGB col) {
    GpSolidFill* b = NULL;
    if (GdipCreateSolidFill(col, &b) == Ok) {
        GdipFillEllipse(g, (GpBrush*)b, cx - r, cy - r, r * 2.0f, r * 2.0f);
        GdipDeleteBrush((GpBrush*)b);
    }
}

static void StrokeCircle(GpGraphics* g, REAL cx, REAL cy, REAL r, ARGB col, REAL penW) {
    GpPen* pen = NULL;
    if (GdipCreatePen1(col, penW, UnitPixel, &pen) == Ok) {
        GdipDrawEllipse(g, pen, cx - r, cy - r, r * 2.0f, r * 2.0f);
        GdipDeletePen(pen);
    }
}

static void DrawLineSeg(GpGraphics* g, REAL x1, REAL y1, REAL x2, REAL y2, ARGB col, REAL w) {
    GpPen* pen = NULL;
    if (GdipCreatePen1(col, w, UnitPixel, &pen) == Ok) {
        GdipDrawLine(g, pen, x1, y1, x2, y2);
        GdipDeletePen(pen);
    }
}

static void DrawTextUI(HDC hdc, const char* txt, RECT r, int pxH, int weight, COLORREF col, UINT fmt) {
    HFONT f = CreateFontA(pxH, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, col);
    DrawTextA(hdc, txt, -1, &r, fmt | DT_NOPREFIX);
    SelectObject(hdc, old);
    DeleteObject(f);
}

// ----------------- HD Map Loader & Canvas -----------------

static int EnsureMapImageLoaded(void) {
    if (gMapImage != NULL) return 1;
    if (gMapLoadedAttempted) return 0;
    gMapLoadedAttempted = 1;

    WCHAR exePath[1024];
    WCHAR mapPath[1100];
    DWORD len = GetModuleFileNameW(NULL, exePath, 1023);
    if (len > 0 && len < 1023) {
        exePath[len] = L'\0';
        WCHAR* lastSlash = wcsrchr(exePath, L'\\');
        if (lastSlash != NULL) {
            *(lastSlash + 1) = L'\0';
            swprintf(mapPath, 1100, L"%sdelhi_metro_map.png", exePath);
        } else {
            wcscpy(mapPath, L"delhi_metro_map.png");
        }
    } else {
        wcscpy(mapPath, L"delhi_metro_map.png");
    }

    if (GetFileAttributesW(mapPath) == INVALID_FILE_ATTRIBUTES) {
        wcscpy(mapPath, L"delhi_metro_map.png");
    }

    if (GdipLoadImageFromFile(mapPath, &gMapImage) != Ok || gMapImage == NULL) {
        gMapImage = NULL;
        return 0;
    }

    GdipGetImageWidth(gMapImage, &gImgW);
    GdipGetImageHeight(gMapImage, &gImgH);
    if (gImgW == 0 || gImgH == 0) {
        GdipDisposeImage(gMapImage);
        gMapImage = NULL;
        return 0;
    }

    gMapZoom = 1.0;
    gViewCenterX = (double)gImgW * 0.5;
    gViewCenterY = (double)gImgH * 0.5;
    return 1;
}

static double GetBaseScale(int cw, int ch) {
    if (gImgW == 0 || gImgH == 0 || cw <= 0 || ch <= 0) return 1.0;
    double sx = (double)cw / (double)gImgW;
    double sy = (double)ch / (double)gImgH;
    return (sx < sy) ? sx : sy;
}

static void ClampViewCenter(int cw, int ch) {
    if (gImgW == 0 || gImgH == 0 || cw <= 0 || ch <= 0) return;
    double scale = GetBaseScale(cw, ch) * gMapZoom;
    double visW = (double)cw / scale;
    double visH = (double)ch / scale;
    if (visW >= (double)gImgW) gViewCenterX = (double)gImgW * 0.5;
    else {
        double hw = visW * 0.5;
        if (gViewCenterX < hw) gViewCenterX = hw;
        if (gViewCenterX > (double)gImgW - hw) gViewCenterX = (double)gImgW - hw;
    }
    if (visH >= (double)gImgH) gViewCenterY = (double)gImgH * 0.5;
    else {
        double hh = visH * 0.5;
        if (gViewCenterY < hh) gViewCenterY = hh;
        if (gViewCenterY > (double)gImgH - hh) gViewCenterY = (double)gImgH - hh;
    }
}

static void ZoomMapAtPoint(double factor, int ptX, int ptY) {
    if (gMapImage == NULL || hMapCanvas == NULL) return;
    RECT rc;
    GetClientRect(hMapCanvas, &rc);
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return;

    double baseScale = GetBaseScale(cw, ch);
    double oldScale = baseScale * gMapZoom;
    double ax = gViewCenterX + ((double)ptX - cw * 0.5) / oldScale;
    double ay = gViewCenterY + ((double)ptY - ch * 0.5) / oldScale;

    double nz = gMapZoom * factor;
    if (nz < MAP_MIN_ZOOM) nz = MAP_MIN_ZOOM;
    if (nz > MAP_MAX_ZOOM) nz = MAP_MAX_ZOOM;
    if (fabs(nz - gMapZoom) < 0.0001) return;

    gMapZoom = nz;
    double newScale = baseScale * gMapZoom;
    gViewCenterX = ax - ((double)ptX - cw * 0.5) / newScale;
    gViewCenterY = ay - ((double)ptY - ch * 0.5) / newScale;
    ClampViewCenter(cw, ch);
    InvalidateRect(hMapCanvas, NULL, FALSE);
}

static void ResetMapView(void) {
    if (gImgW > 0 && gImgH > 0) {
        gMapZoom = 1.0;
        gViewCenterX = (double)gImgW * 0.5;
        gViewCenterY = (double)gImgH * 0.5;
        if (hMapCanvas) InvalidateRect(hMapCanvas, NULL, FALSE);
    }
}

static LRESULT CALLBACK MapCanvasProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int cw = rc.right - rc.left, ch = rc.bottom - rc.top;

            if (cw > 0 && ch > 0) {
                HDC memDC = CreateCompatibleDC(hdc);
                HBITMAP memBmp = CreateCompatibleBitmap(hdc, cw, ch);
                HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

                HBRUSH bgBr = CreateSolidBrush(RGB(252, 252, 253));
                FillRect(memDC, &rc, bgBr);
                DeleteObject(bgBr);

                if (gMapImage != NULL && gImgW > 0 && gImgH > 0) {
                    ClampViewCenter(cw, ch);
                    double scale = GetBaseScale(cw, ch) * gMapZoom;
                    double imgL = cw * 0.5 - gViewCenterX * scale;
                    double imgT = ch * 0.5 - gViewCenterY * scale;

                    double dstL = imgL < 0.0 ? 0.0 : imgL;
                    double dstT = imgT < 0.0 ? 0.0 : imgT;
                    double dstR = (imgL + gImgW * scale) > cw ? cw : (imgL + gImgW * scale);
                    double dstB = (imgT + gImgH * scale) > ch ? ch : (imgT + gImgH * scale);

                    if (dstR > dstL && dstB > dstT) {
                        double srcL = (dstL - imgL) / scale;
                        double srcT = (dstT - imgT) / scale;
                        double srcW = (dstR - dstL) / scale;
                        double srcH = (dstB - dstT) / scale;
                        if (srcL < 0.0) srcL = 0.0;
                        if (srcT < 0.0) srcT = 0.0;
                        if (srcL + srcW > gImgW) srcW = gImgW - srcL;
                        if (srcT + srcH > gImgH) srcH = gImgH - srcT;

                        GpGraphics* gfx = NULL;
                        if (GdipCreateFromHDC(memDC, &gfx) == Ok && gfx != NULL) {
                            GdipSetInterpolationMode(gfx, InterpolationModeHighQualityBicubic);
                            GdipSetPixelOffsetMode(gfx, PixelOffsetModeHighQuality);
                            GdipSetSmoothingMode(gfx, SmoothingModeHighQuality);

                            GdipDrawImageRectRect(gfx, gMapImage,
                                (REAL)dstL, (REAL)dstT, (REAL)(dstR - dstL), (REAL)(dstB - dstT),
                                (REAL)srcL, (REAL)srcT, (REAL)srcW, (REAL)srcH,
                                UnitPixel, NULL, NULL, NULL);

                            char zBuf[96];
                            snprintf(zBuf, sizeof(zBuf), "%d%%  |  Scroll to Zoom (HD)  |  Drag to Pan",
                                     (int)(gMapZoom * 100.0 + 0.5));
                            FillRoundRect(gfx, 12.0f, (REAL)(ch - 36), 310.0f, 24.0f, 6.0f, 0xDC18181B);
                            GdipDeleteGraphics(gfx);

                            RECT zRc = { 20, ch - 36, 318, ch - 12 };
                            DrawTextUI(memDC, zBuf, zRc, 12, FW_NORMAL, RGB(244, 244, 245), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                        }
                    }
                } else {
                    RECT mr = { 20, 20, cw - 20, ch - 20 };
                    DrawTextUI(memDC, "delhi_metro_map.png not found next to metro_gui.exe",
                               mr, 15, FW_SEMIBOLD, RGB(153, 27, 27), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }

                HPEN bPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
                HPEN oldPen = (HPEN)SelectObject(memDC, bPen);
                HBRUSH oldBr = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
                Rectangle(memDC, 0, 0, cw, ch);
                SelectObject(memDC, oldBr);
                SelectObject(memDC, oldPen);
                DeleteObject(bPen);

                BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
                SelectObject(memDC, oldBmp);
                DeleteObject(memBmp);
                DeleteDC(memDC);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            ZoomMapAtPoint((delta > 0) ? 1.25 : (1.0 / 1.25), pt.x, pt.y);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            gIsDragging = 1;
            gDragLast.x = GET_X_LPARAM(lParam);
            gDragLast.y = GET_Y_LPARAM(lParam);
            SetCapture(hwnd);
            SetCursor(LoadCursor(NULL, IDC_SIZEALL));
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (gIsDragging && gMapImage != NULL) {
                int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
                int dx = x - gDragLast.x, dy = y - gDragLast.y;
                gDragLast.x = x; gDragLast.y = y;
                RECT rc; GetClientRect(hwnd, &rc);
                double scale = GetBaseScale(rc.right - rc.left, rc.bottom - rc.top) * gMapZoom;
                if (scale > 0.0) {
                    gViewCenterX -= dx / scale;
                    gViewCenterY -= dy / scale;
                    ClampViewCenter(rc.right - rc.left, rc.bottom - rc.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (gIsDragging) {
                gIsDragging = 0;
                ReleaseCapture();
                SetCursor(LoadCursor(NULL, IDC_HAND));
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK:
            ZoomMapAtPoint(1.8, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                SetCursor(LoadCursor(NULL, gIsDragging ? IDC_SIZEALL : IDC_HAND));
                return TRUE;
            }
            break;
        case WM_KEYDOWN: {
            RECT rc; GetClientRect(hwnd, &rc);
            int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
            double scale = GetBaseScale(cw, ch) * gMapZoom;
            double step = (scale > 0.0) ? (90.0 / scale) : 100.0;
            if (wParam == VK_OEM_PLUS || wParam == VK_ADD) { ZoomMapAtPoint(1.3, cw / 2, ch / 2); return 0; }
            if (wParam == VK_OEM_MINUS || wParam == VK_SUBTRACT) { ZoomMapAtPoint(1.0 / 1.3, cw / 2, ch / 2); return 0; }
            if (wParam == '0' || wParam == 'R') { ResetMapView(); return 0; }
            if (wParam == VK_LEFT)  { gViewCenterX -= step; ClampViewCenter(cw, ch); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (wParam == VK_RIGHT) { gViewCenterX += step; ClampViewCenter(cw, ch); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (wParam == VK_UP)    { gViewCenterY -= step; ClampViewCenter(cw, ch); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (wParam == VK_DOWN)  { gViewCenterY += step; ClampViewCenter(cw, ch); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            break;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

// ----------------- Layout Helpers -----------------

static void LayoutFilterPills(RECT* pills, int x0, int y0, int maxW) {
    int cx = x0, cy = y0;
    int pillH = 28;
    int gapX = 7, gapY = 7;

    for (int i = 0; i <= NUM_LINES; i++) {
        const char* txt = (i == 0) ? "All Lines" : LINES[i - 1].label;
        int pw = (i == 0) ? 76 : ((int)strlen(txt) * 7 + 34);
        if (pw < 74) pw = 74;
        if (cx + pw > x0 + maxW && cx > x0) {
            cx = x0;
            cy += pillH + gapY;
        }
        SetRect(&pills[i], cx, cy, cx + pw, cy + pillH);
        cx += pw + gapX;
    }
}

static void ComputeLayout(int w, int h) {
    if (w < 880) w = 880;
    if (h < 560) h = 560;

    int sideW = 196;
    SetRect(&rcSidebar, 0, 0, sideW, h);

    if (gFullMapMode && gActivePage == PAGE_MAP) {
        SetRect(&rcWorkspace, 0, 0, w, h);
    } else {
        SetRect(&rcWorkspace, sideW, 0, w, h);
    }

    for (int i = 0; i < 4; i++) {
        int ny = 86 + i * 44;
        SetRect(&rcNav[i], 12, ny, sideW - 12, ny + 36);
    }

    int pad = 22;
    int wx = rcWorkspace.left + pad;
    int wy = rcWorkspace.top + 16;
    int ww = (rcWorkspace.right - rcWorkspace.left) - 2 * pad;
    int wh = (rcWorkspace.bottom - rcWorkspace.top) - 32;

    // 1. Route Finder Top Search Bar
    SetRect(&rcSearchBar, wx, wy, wx + ww, wy + 76);

    int innerX = wx + 16;
    int innerY = wy + 32;
    int findBtnW = 108;
    int modeW = 192;
    int swapW = 32;
    int gaps = 10 + 8 + 8 + 14 + 12;
    int comboW = (ww - 32 - findBtnW - modeW - swapW - gaps) / 2;
    if (comboW < 150) comboW = 150;

    SetRect(&rcFromWrap, innerX, innerY, innerX + comboW, innerY + 32);
    SetRect(&rcBtnSwap,  rcFromWrap.right + 8, innerY, rcFromWrap.right + 8 + swapW, innerY + 32);
    SetRect(&rcToWrap,   rcBtnSwap.right + 8, innerY, rcBtnSwap.right + 8 + comboW, innerY + 32);

    int modeX = rcToWrap.right + 14;
    SetRect(&rcModeBfs, modeX, innerY, modeX + (modeW / 2), innerY + 32);
    SetRect(&rcModeInt, modeX + (modeW / 2), innerY, modeX + modeW, innerY + 32);

    SetRect(&rcBtnFind, rcSearchBar.right - 16 - findBtnW, innerY, rcSearchBar.right - 16, innerY + 32);

    SetRect(&rcMetricsStrip, wx, rcSearchBar.bottom + 14, wx + ww, rcSearchBar.bottom + 84);
    SetRect(&rcTimelineCard, wx, rcMetricsStrip.bottom + 14, wx + ww, wy + wh);

    // 2. Metro Lines Page Filter Pills (all 11 lines + All Lines)
    LayoutFilterPills(rcLinePills, wx, wy + 38, ww);
    int linesBodyTop = rcLinePills[NUM_LINES].bottom + 12;
    SetRect(&rcLinesBody, wx, linesBodyTop, wx + ww, wy + wh);

    // 3. HD Metro Map Page Controls + Canvas
    int mapCtrlY = wy + 38;
    SetRect(&rcMapZoomIn,  wx,       mapCtrlY, wx + 78,  mapCtrlY + 30);
    SetRect(&rcMapZoomOut, wx + 86,  mapCtrlY, wx + 164, mapCtrlY + 30);
    SetRect(&rcMapReset,   wx + 172, mapCtrlY, wx + 266, mapCtrlY + 30);
    SetRect(&rcMapFull,    wx + ww - 114, mapCtrlY, wx + ww, mapCtrlY + 30);
    SetRect(&rcMapFrame,   wx, mapCtrlY + 40, wx + ww, wy + wh);

    // 4. Graph Edges Page Filter Pills + Card
    LayoutFilterPills(rcGraphPills, wx, wy + 38, ww);
    int graphCardTop = rcGraphPills[NUM_LINES].bottom + 12;
    SetRect(&rcGraphCard, wx, graphCardTop, wx + ww, wy + wh);
}

static void ApplyChildPositions(void) {
    int showRouteCombos = (gActivePage == PAGE_ROUTE);

    if (hComboStart) {
        ShowWindow(hComboStart, showRouteCombos ? SW_SHOW : SW_HIDE);
        MoveWindow(hComboStart, rcFromWrap.left + 4, rcFromWrap.top + 3,
                   (rcFromWrap.right - rcFromWrap.left) - 8, 340, TRUE);
    }
    if (hComboDest) {
        ShowWindow(hComboDest, showRouteCombos ? SW_SHOW : SW_HIDE);
        MoveWindow(hComboDest, rcToWrap.left + 4, rcToWrap.top + 3,
                   (rcToWrap.right - rcToWrap.left) - 8, 340, TRUE);
    }

    if (hMapCanvas) {
        if (gActivePage == PAGE_MAP) {
            MoveWindow(hMapCanvas, rcMapFrame.left, rcMapFrame.top,
                       rcMapFrame.right - rcMapFrame.left,
                       rcMapFrame.bottom - rcMapFrame.top, TRUE);
            ShowWindow(hMapCanvas, SW_SHOW);
            InvalidateRect(hMapCanvas, NULL, FALSE);
        } else {
            ShowWindow(hMapCanvas, SW_HIDE);
        }
    }
}

static int HitTest(POINT pt) {
    if (!(gFullMapMode && gActivePage == PAGE_MAP)) {
        if (PtInRect(&rcNav[0], pt)) return HIT_NAV_ROUTE;
        if (PtInRect(&rcNav[1], pt)) return HIT_NAV_LINES;
        if (PtInRect(&rcNav[2], pt)) return HIT_NAV_MAP;
        if (PtInRect(&rcNav[3], pt)) return HIT_NAV_GRAPH;
    }

    if (gActivePage == PAGE_ROUTE) {
        if (PtInRect(&rcBtnSwap, pt)) return HIT_BTN_SWAP;
        if (PtInRect(&rcModeBfs, pt)) return HIT_MODE_BFS;
        if (PtInRect(&rcModeInt, pt)) return HIT_MODE_INTERCHANGE;
        if (PtInRect(&rcBtnFind, pt)) return HIT_BTN_FIND;
    } else if (gActivePage == PAGE_LINES) {
        for (int i = 0; i <= NUM_LINES; i++) {
            if (PtInRect(&rcLinePills[i], pt)) return HIT_LINE_PILL_BASE + i;
        }
        if (gLineFilter == -1 && gLineCardsVisible && PtInRect(&rcLinesBody, pt)) {
            for (int i = 0; i < NUM_LINES; i++) {
                if (PtInRect(&rcLineCards[i], pt)) return HIT_LINE_CARD_BASE + i;
            }
        } else if (gLineFilter >= 0 && PtInRect(&rcLinesBody, pt)) {
            for (int i = 0; i < gStationHitCount; i++) {
                if (PtInRect(&gStationHitRects[i], pt)) return HIT_STATION_BASE + gStationHitIds[i];
            }
        }
    } else if (gActivePage == PAGE_MAP) {
        if (PtInRect(&rcMapZoomIn, pt))  return HIT_MAP_ZOOM_IN;
        if (PtInRect(&rcMapZoomOut, pt)) return HIT_MAP_ZOOM_OUT;
        if (PtInRect(&rcMapReset, pt))   return HIT_MAP_RESET;
        if (PtInRect(&rcMapFull, pt))    return HIT_MAP_FULL;
    } else if (gActivePage == PAGE_GRAPH) {
        for (int i = 0; i <= NUM_LINES; i++) {
            if (PtInRect(&rcGraphPills[i], pt)) return HIT_GRAPH_PILL_BASE + i;
        }
    }

    return HIT_NONE;
}

static void RunRouteSearch(void) {
    int start = GetSelectedStationId(hComboStart);
    int dest  = GetSelectedStationId(hComboDest);
    gRouteScrollY = 0;

    if (start >= 0 && dest >= 0) {
        computeRouteDetail(&metro, start, dest, gPreferMinInterchange, &gRoute);
    } else {
        memset(&gRoute, 0, sizeof(gRoute));
    }

    InvalidateRect(hMainWnd, NULL, FALSE);
}

static void SwitchPage(int page) {
    gActivePage = page;
    if (page != PAGE_MAP) gFullMapMode = 0;
    if (page == PAGE_MAP) {
        HCURSOR prev = SetCursor(LoadCursor(NULL, IDC_WAIT));
        EnsureMapImageLoaded();
        SetCursor(prev);
    }

    RECT rc;
    GetClientRect(hMainWnd, &rc);
    ComputeLayout(rc.right - rc.left, rc.bottom - rc.top);
    ApplyChildPositions();
    InvalidateRect(hMainWnd, NULL, FALSE);
    if (page == PAGE_MAP && hMapCanvas) SetFocus(hMapCanvas);
}

// ----------------- Shared Pill Row Painter -----------------

static void PaintLineFilterPills(HDC hdc, GpGraphics* g, const RECT* pills, int activeIdx, int baseHitId) {
    for (int i = 0; i <= NUM_LINES; i++) {
        int isAll = (i == 0);
        int lineIdx = i - 1;
        int active = (isAll ? (activeIdx == -1) : (activeIdx == lineIdx));
        int hov = (gHoverHit == baseHitId + i);

        REAL px = (REAL)pills[i].left, py = (REAL)pills[i].top;
        REAL pw = (REAL)(pills[i].right - pills[i].left), ph = 28.0f;

        ARGB fill = active ? (isAll ? 0xFF18181B : LINES[lineIdx].softBg)
                           : (hov ? 0xFFF1F5F9 : 0xFFFFFFFF);
        ARGB bdr  = active ? (isAll ? 0xFF18181B : LINES[lineIdx].color) : 0xFFCBD5E1;

        FillRoundRect(g, px, py, pw, ph, 14.0f, fill);
        StrokeRoundRect(g, px, py, pw, ph, 14.0f, bdr, active ? 1.5f : 1.0f);

        if (isAll) {
            DrawTextUI(hdc, "All Lines", pills[i], 12, active ? FW_BOLD : FW_SEMIBOLD,
                       active ? RGB(255, 255, 255) : RGB(71, 85, 105), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            FillCircle(g, px + 13.0f, py + ph * 0.5f, 4.0f, LINES[lineIdx].color);
            RECT rt = { (int)px + 22, (int)py, (int)(px + pw - 6), (int)(py + ph) };
            DrawTextUI(hdc, LINES[lineIdx].label, rt, 12, active ? FW_BOLD : FW_SEMIBOLD,
                       active ? LINES[lineIdx].textRgb : RGB(63, 63, 70), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

// ----------------- Page Paint Routines -----------------

static void PaintSidebar(HDC hdc, GpGraphics* g) {
    int sh = rcSidebar.bottom - rcSidebar.top;
    int sw = rcSidebar.right - rcSidebar.left;

    FillRoundRect(g, 0, 0, (REAL)sw, (REAL)sh, 0.0f, 0xFFFFFFFF);
    DrawLineSeg(g, (REAL)(sw - 1), 0.0f, (REAL)(sw - 1), (REAL)sh, 0xFFE5E7EB, 1.0f);

    // Minimal geometric monogram
    FillRoundRect(g, 18.0f, 20.0f, 30.0f, 30.0f, 7.0f, 0xFF18181B);
    DrawLineSeg(g, 25.0f, 41.0f, 33.0f, 29.0f, 0xFFFFFFFF, 1.6f);
    DrawLineSeg(g, 33.0f, 29.0f, 41.0f, 38.0f, 0xFFFFFFFF, 1.6f);
    FillCircle(g, 25.0f, 41.0f, 2.4f, 0xFFDC2626);
    FillCircle(g, 33.0f, 29.0f, 2.4f, 0xFF8B5CF6);
    FillCircle(g, 41.0f, 38.0f, 2.4f, 0xFF3B82F6);

    RECT rBrand = { 56, 17, sw - 10, 37 };
    RECT rSub   = { 56, 36, sw - 10, 52 };
    DrawTextUI(hdc, "MetroGraph", rBrand, 17, FW_BOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, "Delhi NCR Engine", rSub, 11, FW_NORMAL, RGB(113, 113, 122), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    DrawLineSeg(g, 16.0f, 68.0f, (REAL)(sw - 16), 68.0f, 0xFFF1F5F9, 1.0f);

    const char* labels[4] = { "Route Finder", "Metro Lines", "HD Metro Map", "Graph Edges" };
    int hitIds[4] = { HIT_NAV_ROUTE, HIT_NAV_LINES, HIT_NAV_MAP, HIT_NAV_GRAPH };

    for (int i = 0; i < 4; i++) {
        int active = (gActivePage == i);
        int hovered = (gHoverHit == hitIds[i]);
        REAL nx = (REAL)rcNav[i].left, ny = (REAL)rcNav[i].top;
        REAL nw = (REAL)(rcNav[i].right - rcNav[i].left), nh = (REAL)(rcNav[i].bottom - rcNav[i].top);

        if (active) {
            FillRoundRect(g, nx, ny, nw, nh, 8.0f, 0xFFF1F5F9);
            FillRoundRect(g, nx, ny + 8.0f, 3.5f, nh - 16.0f, 2.0f, 0xFF18181B);
        } else if (hovered) {
            FillRoundRect(g, nx, ny, nw, nh, 8.0f, 0xFFF8FAFC);
        }

        ARGB dotCol = active ? 0xFF18181B : 0xFFCBD5E1;
        if (i == 1) dotCol = active ? 0xFF7C3AED : 0xFFA78BFA;
        FillCircle(g, nx + 18.0f, ny + nh * 0.5f, 3.5f, dotCol);

        RECT rTxt = { (int)nx + 30, (int)ny, (int)(nx + nw - 8), (int)(ny + nh) };
        DrawTextUI(hdc, labels[i], rTxt, 14, active ? FW_SEMIBOLD : FW_NORMAL,
                   active ? RGB(15, 23, 42) : RGB(82, 82, 91), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // Dynamic Network Stats footer card
    FillRoundRect(g, 14.0f, (REAL)(sh - 102), (REAL)(sw - 28), 86.0f, 8.0f, 0xFFF8FAFC);
    StrokeRoundRect(g, 14.0f, (REAL)(sh - 102), (REAL)(sw - 28), 86.0f, 8.0f, 0xFFE2E8F0, 1.0f);

    char sLine1[48], sLine2[48], sLine3[48];
    snprintf(sLine1, sizeof(sLine1), "Stations (V): %d", metro.numStations);
    snprintf(sLine2, sizeof(sLine2), "Tracks (E): %d", gTotalUniqueEdges);
    snprintf(sLine3, sizeof(sLine3), "Lines: %d  |  BFS O(V+E)", NUM_LINES);

    RECT f0 = { 24, sh - 95, sw - 18, sh - 78 };
    RECT f1 = { 24, sh - 77, sw - 18, sh - 60 };
    RECT f2 = { 24, sh - 59, sw - 18, sh - 42 };
    RECT f3 = { 24, sh - 41, sw - 18, sh - 24 };
    DrawTextUI(hdc, "NETWORK GRAPH", f0, 10, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, sLine1, f1, 12, FW_SEMIBOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, sLine2, f2, 12, FW_NORMAL,   RGB(63, 63, 70), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, sLine3, f3, 11, FW_NORMAL,   RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static void PaintRoutePage(HDC hdc, GpGraphics* g) {
    // 1. Horizontal Search Bar
    REAL sx = (REAL)rcSearchBar.left, sy = (REAL)rcSearchBar.top;
    REAL sw = (REAL)(rcSearchBar.right - rcSearchBar.left), sh = (REAL)(rcSearchBar.bottom - rcSearchBar.top);
    FillRoundRect(g, sx, sy, sw, sh, 10.0f, 0xFFFFFFFF);
    StrokeRoundRect(g, sx, sy, sw, sh, 10.0f, 0xFFE2E8F0, 1.0f);

    char origHdr[48], destHdr[48];
    snprintf(origHdr, sizeof(origHdr), "ORIGIN STATION (%d TOTAL, A-Z)", metro.numStations);
    snprintf(destHdr, sizeof(destHdr), "DESTINATION STATION (TYPE TO JUMP)");
    RECT rOrigLbl = { rcFromWrap.left, rcSearchBar.top + 10, rcFromWrap.right + 20, rcSearchBar.top + 26 };
    RECT rDestLbl = { rcToWrap.left,   rcSearchBar.top + 10, rcToWrap.right + 20,   rcSearchBar.top + 26 };
    RECT rModeLbl = { rcModeBfs.left,  rcSearchBar.top + 10, rcModeInt.right,       rcSearchBar.top + 26 };
    DrawTextUI(hdc, origHdr,             rOrigLbl, 10, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, destHdr,             rDestLbl, 10, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, "OPTIMIZATION MODE", rModeLbl, 10, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    StrokeRoundRect(g, (REAL)rcFromWrap.left, (REAL)rcFromWrap.top,
                    (REAL)(rcFromWrap.right - rcFromWrap.left), 32.0f, 6.0f, 0xFFCBD5E1, 1.0f);
    StrokeRoundRect(g, (REAL)rcToWrap.left, (REAL)rcToWrap.top,
                    (REAL)(rcToWrap.right - rcToWrap.left), 32.0f, 6.0f, 0xFFCBD5E1, 1.0f);

    FillRoundRect(g, (REAL)rcBtnSwap.left, (REAL)rcBtnSwap.top, 32.0f, 32.0f, 6.0f,
                  (gHoverHit == HIT_BTN_SWAP) ? 0xFFE2E8F0 : 0xFFF8FAFC);
    StrokeRoundRect(g, (REAL)rcBtnSwap.left, (REAL)rcBtnSwap.top, 32.0f, 32.0f, 6.0f, 0xFFCBD5E1, 1.0f);
    DrawTextUI(hdc, "<->", rcBtnSwap, 12, FW_BOLD, RGB(51, 65, 85), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Mode Segmented Control
    FillRoundRect(g, (REAL)rcModeBfs.left, (REAL)rcModeBfs.top,
                  (REAL)(rcModeInt.right - rcModeBfs.left), 32.0f, 6.0f, 0xFFF1F5F9);
    StrokeRoundRect(g, (REAL)rcModeBfs.left, (REAL)rcModeBfs.top,
                    (REAL)(rcModeInt.right - rcModeBfs.left), 32.0f, 6.0f, 0xFFE2E8F0, 1.0f);

    RECT activeSeg = gPreferMinInterchange ? rcModeInt : rcModeBfs;
    FillRoundRect(g, (REAL)(activeSeg.left + 2), (REAL)(activeSeg.top + 2),
                  (REAL)(activeSeg.right - activeSeg.left - 4), 28.0f, 5.0f, 0xFFFFFFFF);
    StrokeRoundRect(g, (REAL)(activeSeg.left + 2), (REAL)(activeSeg.top + 2),
                    (REAL)(activeSeg.right - activeSeg.left - 4), 28.0f, 5.0f, 0xFFCBD5E1, 1.0f);

    DrawTextUI(hdc, "Fewest Stops",  rcModeBfs, 12, gPreferMinInterchange ? FW_NORMAL : FW_SEMIBOLD,
               gPreferMinInterchange ? RGB(100, 116, 139) : RGB(15, 23, 42), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, "Min Transfers", rcModeInt, 12, gPreferMinInterchange ? FW_SEMIBOLD : FW_NORMAL,
               gPreferMinInterchange ? RGB(15, 23, 42) : RGB(100, 116, 139), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    FillRoundRect(g, (REAL)rcBtnFind.left, (REAL)rcBtnFind.top,
                  (REAL)(rcBtnFind.right - rcBtnFind.left), 32.0f, 6.0f,
                  (gHoverHit == HIT_BTN_FIND) ? 0xFF334155 : 0xFF18181B);
    DrawTextUI(hdc, "Find Route", rcBtnFind, 13, FW_SEMIBOLD, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // 2. Metrics Strip
    REAL mx = (REAL)rcMetricsStrip.left, my = (REAL)rcMetricsStrip.top;
    REAL mw = (REAL)(rcMetricsStrip.right - rcMetricsStrip.left), mh = (REAL)(rcMetricsStrip.bottom - rcMetricsStrip.top);
    FillRoundRect(g, mx, my, mw, mh, 10.0f, 0xFFFFFFFF);
    StrokeRoundRect(g, mx, my, mw, mh, 10.0f, 0xFFE2E8F0, 1.0f);

    const char* mLabels[4] = { "SHORTEST ROUTE", "DISTANCE", "TICKET FARE", "EST. TIME & TRANSFERS" };
    char mVals[4][64];
    if (gRoute.found) {
        snprintf(mVals[0], sizeof(mVals[0]), "%d Stops", gRoute.totalStops);
        snprintf(mVals[1], sizeof(mVals[1]), "%.1f km", gRoute.totalDistanceKm);
        snprintf(mVals[2], sizeof(mVals[2]), "Rs. %d", gRoute.totalFareRs);
        snprintf(mVals[3], sizeof(mVals[3]), "%d min | %d Transfer%s",
                 gRoute.totalTimeMin, gRoute.numInterchanges, gRoute.numInterchanges == 1 ? "" : "s");
    } else {
        strcpy(mVals[0], "--"); strcpy(mVals[1], "-- km"); strcpy(mVals[2], "Rs. --"); strcpy(mVals[3], "--");
    }

    int colW = (int)mw / 4;
    for (int i = 0; i < 4; i++) {
        int cx = (int)mx + i * colW;
        if (i > 0) DrawLineSeg(g, (REAL)cx, my + 14.0f, (REAL)cx, my + mh - 14.0f, 0xFFE2E8F0, 1.0f);
        RECT rL = { cx + 18, (int)my + 12, cx + colW - 10, (int)my + 30 };
        RECT rV = { cx + 18, (int)my + 32, cx + colW - 10, (int)(my + mh - 10) };
        DrawTextUI(hdc, mLabels[i], rL, 10, FW_BOLD, RGB(113, 113, 122), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextUI(hdc, mVals[i],   rV, (i == 3) ? 16 : 20, FW_BOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // 3. Visual Route Timeline Card
    REAL tx = (REAL)rcTimelineCard.left, ty = (REAL)rcTimelineCard.top;
    REAL tw = (REAL)(rcTimelineCard.right - rcTimelineCard.left), th = (REAL)(rcTimelineCard.bottom - rcTimelineCard.top);
    FillRoundRect(g, tx, ty, tw, th, 10.0f, 0xFFFFFFFF);
    StrokeRoundRect(g, tx, ty, tw, th, 10.0f, 0xFFE2E8F0, 1.0f);

    RECT rCardHdr = { (int)tx + 20, (int)ty + 10, (int)(tx + tw - 250), (int)ty + 34 };
    DrawTextUI(hdc, "Journey Timeline & Platform Guidance", rCardHdr, 14, FW_SEMIBOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT rModeBadge = { (int)(tx + tw - 270), (int)ty + 10, (int)(tx + tw - 18), (int)ty + 34 };
    DrawTextUI(hdc, gPreferMinInterchange ? "Mode: Min Transfers | Scroll to view all" : "Mode: Fewest Stops (BFS) | Scroll to view",
               rModeBadge, 11, FW_NORMAL, RGB(100, 116, 139), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    DrawLineSeg(g, tx + 16.0f, ty + 42.0f, tx + tw - 16.0f, ty + 42.0f, 0xFFF1F5F9, 1.0f);

    if (!gRoute.found || gRoute.numSteps == 0) {
        RECT rEmpty = { (int)tx + 20, (int)ty + 60, (int)(tx + tw - 20), (int)(ty + th - 20) };
        DrawTextUI(hdc, "Select Origin and Destination stations above and click Find Route.",
                   rEmpty, 14, FW_NORMAL, RGB(113, 113, 122), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gRouteMaxScrollY = 0;
        return;
    }

    RECT clipRc = { (int)tx + 2, (int)ty + 44, (int)(tx + tw - 2), (int)(ty + th - 8) };
    HRGN hRgn = CreateRectRgnIndirect(&clipRc);
    SelectClipRgn(hdc, hRgn);
    GdipSetClipRectI(g, clipRc.left, clipRc.top, clipRc.right - clipRc.left, clipRc.bottom - clipRc.top, CombineModeReplace);

    int totalH = 24;
    for (int i = 0; i < gRoute.numSteps; i++) {
        int stepH = (i == gRoute.numSteps - 1) ? 44 : 58;
        if (gRoute.steps[i].isForkStation) stepH += 32;
        totalH += stepH;
    }
    int visibleH = clipRc.bottom - clipRc.top;
    gRouteMaxScrollY = (totalH > visibleH) ? (totalH - visibleH) : 0;
    if (gRouteScrollY > gRouteMaxScrollY) gRouteScrollY = gRouteMaxScrollY;
    if (gRouteScrollY < 0) gRouteScrollY = 0;

    int curY = clipRc.top + 18 - gRouteScrollY;
    REAL trackX = tx + 42.0f;

    for (int i = 0; i < gRoute.numSteps; i++) {
        const struct RouteStep* st = &gRoute.steps[i];
        int isLast = (i == gRoute.numSteps - 1);
        int stepH = isLast ? 44 : 58;
        if (st->isForkStation) stepH += 32;

        if (curY + stepH >= clipRc.top - 20 && curY <= clipRc.bottom + 20) {
            if (!isLast) {
                DrawLineSeg(g, trackX, (REAL)(curY + 8), trackX, (REAL)(curY + stepH + 8), GetLineArgb(st->outLine), 4.0f);
            }

            const char* dotLine = isLast ? (i > 0 ? gRoute.steps[i - 1].outLine : "Blue") : st->outLine;
            ARGB nodeCol = GetLineArgb(dotLine);
            if (i == 0 || isLast) {
                FillCircle(g, trackX, (REAL)(curY + 8), 8.0f, nodeCol);
                FillCircle(g, trackX, (REAL)(curY + 8), 3.0f, 0xFFFFFFFF);
            } else if (st->isInterchange) {
                FillCircle(g, trackX, (REAL)(curY + 8), 8.5f, 0xFF18181B);
                FillCircle(g, trackX, (REAL)(curY + 8), 5.0f, 0xFFFFFFFF);
                FillCircle(g, trackX, (REAL)(curY + 8), 2.5f, nodeCol);
            } else {
                FillCircle(g, trackX, (REAL)(curY + 8), 6.0f, 0xFFFFFFFF);
                StrokeCircle(g, trackX, (REAL)(curY + 8), 6.0f, nodeCol, 2.5f);
            }

            char nameBuf[96];
            snprintf(nameBuf, sizeof(nameBuf), "%d. %s", i + 1, st->stationName);
            RECT rName = { (int)trackX + 22, curY - 4, (int)trackX + 360, curY + 20 };
            DrawTextUI(hdc, nameBuf, rName, 15, (i == 0 || isLast || st->isInterchange) ? FW_BOLD : FW_SEMIBOLD,
                       RGB(15, 23, 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            if (i == 0) {
                FillRoundRect(g, tx + tw - 110.0f, (REAL)(curY - 1), 84.0f, 20.0f, 4.0f, 0xFFF1F5F9);
                RECT rTag = { (int)(tx + tw - 110), curY - 1, (int)(tx + tw - 26), curY + 19 };
                DrawTextUI(hdc, "ORIGIN", rTag, 10, FW_BOLD, RGB(71, 85, 105), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else if (isLast) {
                FillRoundRect(g, tx + tw - 122.0f, (REAL)(curY - 1), 96.0f, 20.0f, 4.0f, 0xFF18181B);
                RECT rTag = { (int)(tx + tw - 122), curY - 1, (int)(tx + tw - 26), curY + 19 };
                DrawTextUI(hdc, "DESTINATION", rTag, 10, FW_BOLD, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else if (st->isInterchange) {
                char icBuf[64];
                snprintf(icBuf, sizeof(icBuf), "Interchange: %s -> %s", st->prevLine, st->outLine);
                FillRoundRect(g, tx + tw - 238.0f, (REAL)(curY - 2), 212.0f, 22.0f, 5.0f, 0xFFFEF3C7);
                StrokeRoundRect(g, tx + tw - 238.0f, (REAL)(curY - 2), 212.0f, 22.0f, 5.0f, 0xFFFDE68A, 1.0f);
                RECT rIc = { (int)(tx + tw - 234), curY - 2, (int)(tx + tw - 30), curY + 20 };
                DrawTextUI(hdc, icBuf, rIc, 11, FW_BOLD, RGB(146, 64, 14), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            if (!isLast) {
                char linePill[32];
                snprintf(linePill, sizeof(linePill), "%s Line", st->outLine);
                FillRoundRect(g, trackX + 22.0f, (REAL)(curY + 22), 88.0f, 20.0f, 4.0f, GetLineSoftBgArgb(st->outLine));
                StrokeRoundRect(g, trackX + 22.0f, (REAL)(curY + 22), 88.0f, 20.0f, 4.0f, GetLineArgb(st->outLine), 1.0f);
                RECT rLP = { (int)trackX + 22, curY + 22, (int)trackX + 110, curY + 42 };
                DrawTextUI(hdc, linePill, rLP, 11, FW_SEMIBOLD, GetLineTextRgb(st->outLine), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                char dirBuf[180];
                snprintf(dirBuf, sizeof(dirBuf), "Board train: Towards %s  |  %.1f km  |  %d min",
                         st->boardTowards, st->outDistKm, st->outTimeMin);
                RECT rDir = { (int)trackX + 120, curY + 22, (int)(tx + tw - 24), curY + 42 };
                DrawTextUI(hdc, dirBuf, rDir, 12, FW_NORMAL, RGB(82, 82, 91), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                if (st->isForkStation) {
                    REAL fx = trackX + 22.0f, fy = (REAL)(curY + 47);
                    REAL fw = (tx + tw - 26.0f) - fx;
                    FillRoundRect(g, fx, fy, fw, 26.0f, 5.0f, 0xFFFFFBEB);
                    StrokeRoundRect(g, fx, fy, fw, 26.0f, 5.0f, 0xFFF59E0B, 1.0f);
                    char fkBuf[200];
                    snprintf(fkBuf, sizeof(fkBuf),
                             "FORK ALERT: Track splits at %s - verify front LED says \"Towards %s\"",
                             st->stationName, st->boardTowards);
                    RECT rFk = { (int)fx + 10, (int)fy, (int)(fx + fw - 8), (int)(fy + 26) };
                    DrawTextUI(hdc, fkBuf, rFk, 12, FW_SEMIBOLD, RGB(146, 64, 14), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                }
            }
        }
        curY += stepH;
    }

    if (gRouteMaxScrollY > 0) {
        REAL sbX = tx + tw - 9.0f;
        REAL trackH = (REAL)(clipRc.bottom - clipRc.top - 12);
        REAL thumbH = trackH * ((REAL)visibleH / (REAL)totalH);
        if (thumbH < 28.0f) thumbH = 28.0f;
        REAL thumbY = (REAL)clipRc.top + 6.0f + (trackH - thumbH) * ((REAL)gRouteScrollY / (REAL)gRouteMaxScrollY);
        FillRoundRect(g, sbX, thumbY, 4.0f, thumbH, 2.0f, 0xFFCBD5E1);
    }

    GdipResetClip(g);
    SelectClipRgn(hdc, NULL);
    DeleteObject(hRgn);
}

static void PaintLinesPage(HDC hdc, GpGraphics* g) {
    gStationHitCount = 0;
    gLineCardsVisible = 0;

    int wx = rcLinesBody.left;
    int wy = rcWorkspace.top + 16;
    int ww = rcLinesBody.right - rcLinesBody.left;

    char hdrBuf[80];
    snprintf(hdrBuf, sizeof(hdrBuf), "All Delhi Metro Lines & Stations (%d Lines, %d Stations)", NUM_LINES, metro.numStations);
    RECT rH = { wx, wy, wx + 540, wy + 28 };
    DrawTextUI(hdc, hdrBuf, rH, 18, FW_BOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT rTip = { wx + 490, wy + 4, wx + ww, wy + 28 };
    DrawTextUI(hdc, gToastMsg[0] ? gToastMsg : "Click a line to view all stops | Scroll mouse wheel",
               rTip, 12, gToastMsg[0] ? FW_SEMIBOLD : FW_NORMAL,
               gToastMsg[0] ? RGB(29, 78, 216) : RGB(113, 113, 122), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    PaintLineFilterPills(hdc, g, rcLinePills, gLineFilter, HIT_LINE_PILL_BASE);

    int bx = rcLinesBody.left, by = rcLinesBody.top;
    int bw = rcLinesBody.right - rcLinesBody.left;
    int bh = rcLinesBody.bottom - rcLinesBody.top;

    if (gLineFilter == -1) {
        // ALL 11 LINES: Clean Scrollable 3-Column Overview Grid
        gLineCardsVisible = 1;
        RECT clipRc = { bx, by, bx + bw, by + bh };
        HRGN hRgn = CreateRectRgnIndirect(&clipRc);
        SelectClipRgn(hdc, hRgn);
        GdipSetClipRectI(g, clipRc.left, clipRc.top, clipRc.right - clipRc.left, clipRc.bottom - clipRc.top, CombineModeReplace);

        int cols = 3;
        int gap = 14;
        int cardW = (bw - 2 * gap - 10) / cols;
        int cardH = 114;
        int rows = (NUM_LINES + cols - 1) / cols;
        int totalH = rows * (cardH + gap) + 12;
        gLinesMaxScrollY = (totalH > bh) ? (totalH - bh) : 0;
        if (gLinesScrollY > gLinesMaxScrollY) gLinesScrollY = gLinesMaxScrollY;
        if (gLinesScrollY < 0) gLinesScrollY = 0;

        for (int i = 0; i < NUM_LINES; i++) {
            int r = i / cols;
            int c = i % cols;
            int cx = bx + c * (cardW + gap);
            int cy = by + r * (cardH + gap) - gLinesScrollY;
            SetRect(&rcLineCards[i], cx, cy, cx + cardW, cy + cardH);

            int hov = (gHoverHit == HIT_LINE_CARD_BASE + i);
            FillRoundRect(g, (REAL)cx, (REAL)cy, (REAL)cardW, (REAL)cardH, 10.0f, hov ? LINES[i].softBg : 0xFFFFFFFF);
            StrokeRoundRect(g, (REAL)cx, (REAL)cy, (REAL)cardW, (REAL)cardH, 10.0f,
                            hov ? LINES[i].color : 0xFFE2E8F0, hov ? 1.5f : 1.0f);

            // Colored left bar inside card
            FillRoundRect(g, (REAL)(cx + 12), (REAL)(cy + 14), 5.0f, (REAL)(cardH - 28), 2.5f, LINES[i].color);

            RECT rT = { cx + 26, cy + 12, cx + cardW - 12, cy + 34 };
            RECT rC = { cx + 26, cy + 36, cx + cardW - 12, cy + 56 };
            DrawTextUI(hdc, LINES[i].title,    rT, 15, FW_BOLD, RGB(15, 23, 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            DrawTextUI(hdc, LINES[i].corridor, rC, 12, FW_NORMAL, RGB(82, 82, 91), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            // Station count badge + Open link
            char cntBuf[32];
            snprintf(cntBuf, sizeof(cntBuf), "%d Stations", gLineStations[i].count);
            FillRoundRect(g, (REAL)(cx + 26), (REAL)(cy + 70), 88.0f, 24.0f, 5.0f, LINES[i].softBg);
            StrokeRoundRect(g, (REAL)(cx + 26), (REAL)(cy + 70), 88.0f, 24.0f, 5.0f, LINES[i].color, 1.0f);
            RECT rCnt = { cx + 26, cy + 70, cx + 114, cy + 94 };
            DrawTextUI(hdc, cntBuf, rCnt, 11, FW_BOLD, LINES[i].textRgb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            RECT rOpen = { cx + 122, cy + 70, cx + cardW - 14, cy + 94 };
            DrawTextUI(hdc, "View Stops ->", rOpen, 12, FW_SEMIBOLD, LINES[i].textRgb, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }

        if (gLinesMaxScrollY > 0) {
            REAL sbX = (REAL)(bx + bw - 6);
            REAL trackH = (REAL)(bh - 12);
            REAL thumbH = trackH * ((REAL)bh / (REAL)totalH);
            if (thumbH < 28.0f) thumbH = 28.0f;
            REAL thumbY = (REAL)by + 6.0f + (trackH - thumbH) * ((REAL)gLinesScrollY / (REAL)gLinesMaxScrollY);
            FillRoundRect(g, sbX, thumbY, 4.0f, thumbH, 2.0f, 0xFFCBD5E1);
        }

        GdipResetClip(g);
        SelectClipRgn(hdc, NULL);
        DeleteObject(hRgn);
    } else {
        // SINGLE SELECTED LINE: Full Scrollable Color-Coded Interactive Schematic
        int l = gLineFilter;
        const LineMeta* lm = &LINES[l];
        const LineStationList* lst = &gLineStations[l];

        FillRoundRect(g, (REAL)bx, (REAL)by, (REAL)bw, (REAL)bh, 10.0f, 0xFFFFFFFF);
        StrokeRoundRect(g, (REAL)bx, (REAL)by, (REAL)bw, (REAL)bh, 10.0f, 0xFFE2E8F0, 1.0f);

        // Colored top header band
        FillRoundRect(g, (REAL)bx + 1.0f, (REAL)by + 1.0f, (REAL)bw - 2.0f, 54.0f, 9.0f, lm->softBg);
        FillRoundRect(g, (REAL)bx + 16.0f, (REAL)by + 12.0f, 5.0f, 30.0f, 2.5f, lm->color);

        char tBuf[120];
        snprintf(tBuf, sizeof(tBuf), "%s  -  %d Stations", lm->title, lst->count);
        RECT rHT = { bx + 32, by + 9,  bx + bw - 260, by + 31 };
        RECT rHS = { bx + 32, by + 30, bx + bw - 20,  by + 47 };
        DrawTextUI(hdc, tBuf, rHT, 16, FW_BOLD, RGB(15, 23, 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextUI(hdc, "Left-click any station to set Origin  |  Right-click to set Destination  |  Scroll wheel to browse all stations",
                   rHS, 11, FW_NORMAL, RGB(82, 82, 91), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT clipRc = { bx + 2, by + 58, bx + bw - 2, by + bh - 8 };
        HRGN hRgn = CreateRectRgnIndirect(&clipRc);
        SelectClipRgn(hdc, hRgn);
        GdipSetClipRectI(g, clipRc.left, clipRc.top, clipRc.right - clipRc.left, clipRc.bottom - clipRc.top, CombineModeReplace);

        int rowH = 48;
        int totalH = lst->count * rowH + 24;
        int visH = clipRc.bottom - clipRc.top;
        gLinesMaxScrollY = (totalH > visH) ? (totalH - visH) : 0;
        if (gLinesScrollY > gLinesMaxScrollY) gLinesScrollY = gLinesMaxScrollY;
        if (gLinesScrollY < 0) gLinesScrollY = 0;

        REAL trackX = (REAL)(bx + 54);
        int curY = clipRc.top + 14 - gLinesScrollY;

        for (int k = 0; k < lst->count; k++) {
            int stId = lst->ids[k];
            int nextId = (k + 1 < lst->count) ? lst->ids[k + 1] : -1;
            int hasDirectNext = (nextId >= 0 && GetEdgeDistOnLine(stId, nextId, lm->key) > 0.0f);

            if (curY + rowH >= clipRc.top - 10 && curY <= clipRc.bottom + 10) {
                int hov = (gHoverHit == HIT_STATION_BASE + stId);
                if (hov) {
                    FillRoundRect(g, (REAL)(bx + 20), (REAL)(curY - 6), (REAL)(bw - 44), (REAL)(rowH - 6), 6.0f, lm->softBg);
                }
                if (gStationHitCount < MAX) {
                    SetRect(&gStationHitRects[gStationHitCount], bx + 20, curY - 6, bx + bw - 24, curY + rowH - 12);
                    gStationHitIds[gStationHitCount] = stId;
                    gStationHitCount++;
                }

                if (hasDirectNext) {
                    DrawLineSeg(g, trackX, (REAL)(curY + 10), trackX, (REAL)(curY + rowH + 10), lm->color, 4.0f);
                }

                int deg = GetStationLineDegree(stId, lm->key);
                if (k == 0 || k == lst->count - 1 || deg == 1) {
                    FillCircle(g, trackX, (REAL)(curY + 10), 7.5f, lm->color);
                    FillCircle(g, trackX, (REAL)(curY + 10), 2.8f, 0xFFFFFFFF);
                } else if (deg >= 3) {
                    FillCircle(g, trackX, (REAL)(curY + 10), 8.0f, 0xFFF59E0B);
                    FillCircle(g, trackX, (REAL)(curY + 10), 3.2f, 0xFFFFFFFF);
                } else {
                    FillCircle(g, trackX, (REAL)(curY + 10), 6.0f, 0xFFFFFFFF);
                    StrokeCircle(g, trackX, (REAL)(curY + 10), 6.0f, lm->color, 2.5f);
                }

                char stLabel[96];
                snprintf(stLabel, sizeof(stLabel), "%02d.  %s", k + 1, metro.stations[stId].name);
                RECT rNm = { (int)trackX + 24, curY - 2, (int)trackX + 380, curY + 20 };
                DrawTextUI(hdc, stLabel, rNm, 14, (deg == 1 || deg >= 3) ? FW_BOLD : FW_SEMIBOLD,
                           RGB(15, 23, 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                if (hasDirectNext) {
                    char segInfo[128];
                    snprintf(segInfo, sizeof(segInfo), "%.1f km  |  %d min to %s",
                             GetEdgeDistOnLine(stId, nextId, lm->key),
                             GetEdgeTimeOnLine(stId, nextId, lm->key),
                             metro.stations[nextId].name);
                    RECT rSeg = { (int)trackX + 24, curY + 19, (int)trackX + 420, curY + 34 };
                    DrawTextUI(hdc, segInfo, rSeg, 11, FW_NORMAL, RGB(113, 113, 122), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                } else if (nextId >= 0) {
                    RECT rBr = { (int)trackX + 24, curY + 19, (int)trackX + 420, curY + 34 };
                    DrawTextUI(hdc, "End of branch (next section continues branch line)", rBr, 11, FW_SEMIBOLD, lm->textRgb, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                }

                // Right-side Fork or Interchange badge
                if (deg >= 3) {
                    FillRoundRect(g, (REAL)(bx + bw - 210), (REAL)(curY + 2), 180.0f, 22.0f, 5.0f, 0xFFFEF3C7);
                    StrokeRoundRect(g, (REAL)(bx + bw - 210), (REAL)(curY + 2), 180.0f, 22.0f, 5.0f, 0xFFF59E0B, 1.0f);
                    RECT rFk = { bx + bw - 208, curY + 2, bx + bw - 32, curY + 24 };
                    DrawTextUI(hdc, "TRACK FORK JUNCTION", rFk, 10, FW_BOLD, RGB(146, 64, 14), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                } else {
                    char icTxt[64];
                    GetStationInterchangeText(stId, icTxt, sizeof(icTxt));
                    if (icTxt[0]) {
                        char badge[96];
                        snprintf(badge, sizeof(badge), "Interchange: %s", icTxt);
                        FillRoundRect(g, (REAL)(bx + bw - 246), (REAL)(curY + 2), 216.0f, 22.0f, 5.0f, 0xFFF1F5F9);
                        RECT rIc = { bx + bw - 242, curY + 2, bx + bw - 34, curY + 24 };
                        DrawTextUI(hdc, badge, rIc, 11, FW_SEMIBOLD, RGB(71, 85, 105), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                }
            }
            curY += rowH;
        }

        if (gLinesMaxScrollY > 0) {
            REAL sbX = (REAL)(bx + bw - 9);
            REAL trackH = (REAL)(clipRc.bottom - clipRc.top - 12);
            REAL thumbH = trackH * ((REAL)visH / (REAL)totalH);
            if (thumbH < 28.0f) thumbH = 28.0f;
            REAL thumbY = (REAL)clipRc.top + 6.0f + (trackH - thumbH) * ((REAL)gLinesScrollY / (REAL)gLinesMaxScrollY);
            FillRoundRect(g, sbX, thumbY, 4.0f, thumbH, 2.0f, 0xFFCBD5E1);
        }

        GdipResetClip(g);
        SelectClipRgn(hdc, NULL);
        DeleteObject(hRgn);
    }
}

static void PaintMapPage(HDC hdc, GpGraphics* g) {
    int wx = rcMapFrame.left;
    int wy = rcWorkspace.top + 16;

    RECT rH = { wx, wy, wx + 420, wy + 28 };
    DrawTextUI(hdc, "Delhi Metro Network Map (HD)", rH, 19, FW_BOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT mBtns[4] = { rcMapZoomIn, rcMapZoomOut, rcMapReset, rcMapFull };
    const char* mLbls[4] = { "Zoom +", "Zoom -", "Reset View", gFullMapMode ? "Exit Full" : "Full Screen" };
    int mHits[4] = { HIT_MAP_ZOOM_IN, HIT_MAP_ZOOM_OUT, HIT_MAP_RESET, HIT_MAP_FULL };

    for (int i = 0; i < 4; i++) {
        int hov = (gHoverHit == mHits[i]);
        int dark = (i == 3 && gFullMapMode);
        FillRoundRect(g, (REAL)mBtns[i].left, (REAL)mBtns[i].top,
                      (REAL)(mBtns[i].right - mBtns[i].left), 30.0f, 6.0f,
                      dark ? 0xFF18181B : (hov ? 0xFFF1F5F9 : 0xFFFFFFFF));
        StrokeRoundRect(g, (REAL)mBtns[i].left, (REAL)mBtns[i].top,
                        (REAL)(mBtns[i].right - mBtns[i].left), 30.0f, 6.0f,
                        dark ? 0xFF18181B : 0xFFCBD5E1, 1.0f);
        DrawTextUI(hdc, mLbls[i], mBtns[i], 12, FW_SEMIBOLD,
                   dark ? RGB(255, 255, 255) : RGB(39, 39, 42), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    RECT rTip = { rcMapReset.right + 16, rcMapReset.top, rcMapFull.left - 12, rcMapReset.bottom };
    if (rTip.right > rTip.left + 80) {
        DrawTextUI(hdc, "Zero-blur 6000x4554 HD map  |  Scroll wheel or double-click to zoom",
                   rTip, 12, FW_NORMAL, RGB(113, 113, 122), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
}

static void PaintGraphPage(HDC hdc, GpGraphics* g) {
    int wx = rcGraphCard.left;
    int wy = rcWorkspace.top + 16;
    int ww = rcGraphCard.right - rcGraphCard.left;

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "Network Graph - Adjacency List Inspector (%d Vertices, %d Edges)",
             metro.numStations, gTotalUniqueEdges);
    RECT rH = { wx, wy, wx + ww, wy + 28 };
    DrawTextUI(hdc, hdr, rH, 18, FW_BOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    PaintLineFilterPills(hdc, g, rcGraphPills, gGraphFilter, HIT_GRAPH_PILL_BASE);

    // Build filtered list of station vertices to show
    int visibleIds[MAX];
    int visCount = 0;
    if (gGraphFilter == -1) {
        for (int i = 0; i < metro.numStations; i++) visibleIds[visCount++] = i;
    } else {
        const LineStationList* lst = &gLineStations[gGraphFilter];
        for (int k = 0; k < lst->count; k++) visibleIds[visCount++] = lst->ids[k];
    }

    REAL gx = (REAL)rcGraphCard.left, gy = (REAL)rcGraphCard.top;
    REAL gw = (REAL)(rcGraphCard.right - rcGraphCard.left), gh = (REAL)(rcGraphCard.bottom - rcGraphCard.top);
    FillRoundRect(g, gx, gy, gw, gh, 10.0f, 0xFFFFFFFF);
    StrokeRoundRect(g, gx, gy, gw, gh, 10.0f, 0xFFE2E8F0, 1.0f);

    FillRoundRect(g, gx + 1.0f, gy + 1.0f, gw - 2.0f, 34.0f, 9.0f, 0xFFF8FAFC);
    DrawLineSeg(g, gx, gy + 35.0f, gx + gw, gy + 35.0f, 0xFFE2E8F0, 1.0f);

    char col1Hdr[64];
    snprintf(col1Hdr, sizeof(col1Hdr), "STATION VERTEX (%d SHOWN)", visCount);
    RECT h1 = { (int)gx + 18,  (int)gy + 6, (int)gx + 250, (int)gy + 30 };
    RECT h2 = { (int)gx + 256, (int)gy + 6, (int)(gx + gw - 16), (int)gy + 30 };
    DrawTextUI(hdc, col1Hdr, h1, 11, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextUI(hdc, "ADJACENT EDGES (LINE COLOR  |  NEIGHBOR  |  DISTANCE KM)  -  SCROLL TO BROWSE",
               h2, 11, FW_BOLD, RGB(100, 116, 139), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT clipRc = { (int)gx + 2, (int)gy + 37, (int)(gx + gw - 2), (int)(gy + gh - 6) };
    HRGN hRgn = CreateRectRgnIndirect(&clipRc);
    SelectClipRgn(hdc, hRgn);
    GdipSetClipRectI(g, clipRc.left, clipRc.top, clipRc.right - clipRc.left, clipRc.bottom - clipRc.top, CombineModeReplace);

    int rowH = 42;
    int totalH = visCount * rowH + 16;
    int visH = clipRc.bottom - clipRc.top;
    gGraphMaxScrollY = (totalH > visH) ? (totalH - visH) : 0;
    if (gGraphScrollY > gGraphMaxScrollY) gGraphScrollY = gGraphMaxScrollY;
    if (gGraphScrollY < 0) gGraphScrollY = 0;

    int curY = clipRc.top + 6 - gGraphScrollY;
    for (int idx = 0; idx < visCount; idx++) {
        int stId = visibleIds[idx];
        if (curY + rowH >= clipRc.top && curY <= clipRc.bottom) {
            if (idx % 2 == 1) {
                FillRoundRect(g, gx + 6.0f, (REAL)curY, gw - 16.0f, (REAL)(rowH - 2), 4.0f, 0xFFFAFAFC);
            }
            char vLbl[80];
            snprintf(vLbl, sizeof(vLbl), "[%03d] %s", stId + 1, metro.stations[stId].name);
            RECT rV = { (int)gx + 16, curY, (int)gx + 250, curY + rowH - 2 };
            DrawTextUI(hdc, vLbl, rV, 12, FW_SEMIBOLD, RGB(24, 24, 27), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            int ex = (int)gx + 256;
            struct Node* e = metro.stations[stId].head;
            while (e != NULL) {
                char edgeTxt[96];
                snprintf(edgeTxt, sizeof(edgeTxt), "%s (%.1fkm)", metro.stations[e->dest].name, e->distance);
                int pillW = (int)strlen(edgeTxt) * 6 + 26;
                if (pillW > 220) pillW = 220;
                if (ex + pillW < (int)(gx + gw - 16)) {
                    FillRoundRect(g, (REAL)ex, (REAL)(curY + 8), (REAL)pillW, 24.0f, 5.0f, GetLineSoftBgArgb(e->line));
                    StrokeRoundRect(g, (REAL)ex, (REAL)(curY + 8), (REAL)pillW, 24.0f, 5.0f, GetLineArgb(e->line), 1.0f);
                    FillCircle(g, (REAL)(ex + 10), (REAL)(curY + 20), 3.5f, GetLineArgb(e->line));
                    RECT rE = { ex + 18, curY + 8, ex + pillW - 4, curY + 32 };
                    DrawTextUI(hdc, edgeTxt, rE, 11, FW_SEMIBOLD, RGB(39, 39, 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    ex += pillW + 6;
                }
                e = e->next;
            }
        }
        curY += rowH;
    }

    if (gGraphMaxScrollY > 0) {
        REAL sbX = gx + gw - 9.0f;
        REAL trackH = (REAL)(clipRc.bottom - clipRc.top - 12);
        REAL thumbH = trackH * ((REAL)visH / (REAL)totalH);
        if (thumbH < 24.0f) thumbH = 24.0f;
        REAL thumbY = (REAL)clipRc.top + 6.0f + (trackH - thumbH) * ((REAL)gGraphScrollY / (REAL)gGraphMaxScrollY);
        FillRoundRect(g, sbX, thumbY, 4.0f, thumbH, 2.0f, 0xFFCBD5E1);
    }

    GdipResetClip(g);
    SelectClipRgn(hdc, NULL);
    DeleteObject(hRgn);
}

static void PaintMainWindow(HWND hwnd, HDC hdc) {
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    HBRUSH bgBr = CreateSolidBrush(RGB(247, 248, 250));
    FillRect(memDC, &rc, bgBr);
    DeleteObject(bgBr);

    GpGraphics* g = NULL;
    if (GdipCreateFromHDC(memDC, &g) == Ok && g != NULL) {
        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
        GdipSetPixelOffsetMode(g, PixelOffsetModeHighQuality);

        if (!(gFullMapMode && gActivePage == PAGE_MAP)) {
            PaintSidebar(memDC, g);
        }

        if (gActivePage == PAGE_ROUTE)      PaintRoutePage(memDC, g);
        else if (gActivePage == PAGE_LINES) PaintLinesPage(memDC, g);
        else if (gActivePage == PAGE_MAP)   PaintMapPage(memDC, g);
        else if (gActivePage == PAGE_GRAPH) PaintGraphPage(memDC, g);

        GdipDeleteGraphics(g);
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

// ----------------- Main Window Procedure -----------------

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            hMainWnd = hwnd;
            initGraph(&metro);
            if (!loadDataFromFile(&metro, "metro_data.txt")) {
                loadDataFromFile(&metro, "metro_data.bin");
            }
            BuildLineStationLists();

            hFontCombo = CreateFontA(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

            // CBS_SORT alphabetizes all 262 stations A-Z; CB_SETITEMDATA stores exact stationId!
            hComboStart = CreateWindowA("COMBOBOX", NULL,
                                        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL,
                                        220, 48, 220, 340, hwnd, (HMENU)ID_COMBO_START, NULL, NULL);
            SendMessage(hComboStart, WM_SETFONT, (WPARAM)hFontCombo, TRUE);

            hComboDest = CreateWindowA("COMBOBOX", NULL,
                                       WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL,
                                       470, 48, 220, 340, hwnd, (HMENU)ID_COMBO_DEST, NULL, NULL);
            SendMessage(hComboDest, WM_SETFONT, (WPARAM)hFontCombo, TRUE);

            for (int i = 0; i < metro.numStations; i++) {
                int idx1 = (int)SendMessageA(hComboStart, CB_ADDSTRING, 0, (LPARAM)metro.stations[i].name);
                SendMessageA(hComboStart, CB_SETITEMDATA, (WPARAM)idx1, (LPARAM)i);
                int idx2 = (int)SendMessageA(hComboDest,  CB_ADDSTRING, 0, (LPARAM)metro.stations[i].name);
                SendMessageA(hComboDest,  CB_SETITEMDATA, (WPARAM)idx2, (LPARAM)i);
            }

            // Default route: Kashmere Gate -> Anand Vihar ISBT (showcases Violet + Blue + Yamuna Bank Fork!)
            int defStart = getStationIndex(&metro, "Kashmere Gate");
            int defDest  = getStationIndex(&metro, "Anand Vihar ISBT");
            if (defStart < 0) defStart = 0;
            if (defDest < 0)  defDest  = (metro.numStations > 1) ? 1 : 0;
            SelectStationById(hComboStart, defStart);
            SelectStationById(hComboDest,  defDest);

            hMapCanvas = CreateWindowA("MetroMapCanvasClass", NULL,
                                       WS_CHILD | WS_TABSTOP,
                                       220, 100, 800, 520, hwnd, (HMENU)ID_MAP_CANVAS, NULL, NULL);

            if (gStartInMapMode) SwitchPage(PAGE_MAP);
            else SwitchPage(PAGE_ROUTE);
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintMainWindow(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = 940;
            mmi->ptMinTrackSize.y = 600;
            return 0;
        }

        case WM_SIZE: {
            RECT rc; GetClientRect(hwnd, &rc);
            ComputeLayout(rc.right - rc.left, rc.bottom - rc.top);
            ApplyChildPositions();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if ((id == ID_COMBO_START || id == ID_COMBO_DEST) && code == CBN_SELCHANGE) {
                memset(&gRoute, 0, sizeof(gRoute));
                gRouteScrollY = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            break;
        }

        case WM_MOUSEMOVE: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hit = HitTest(pt);
            if (hit != gHoverHit) {
                gHoverHit = hit;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            break;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT) {
                POINT pt; GetCursorPos(&pt); ScreenToClient(hwnd, &pt);
                if (HitTest(pt) != HIT_NONE) {
                    SetCursor(LoadCursor(NULL, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hit = HitTest(pt);

            if (hit >= HIT_STATION_BASE) {
                int stId = hit - HIT_STATION_BASE;
                if (stId >= 0 && stId < metro.numStations) {
                    SelectStationById(hComboStart, stId);
                    memset(&gRoute, 0, sizeof(gRoute));
                    gRouteScrollY = 0;
                    snprintf(gToastMsg, sizeof(gToastMsg), "Origin set to: %s (Right-click for Destination)",
                             metro.stations[stId].name);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (hit >= HIT_LINE_PILL_BASE && hit <= HIT_LINE_PILL_BASE + NUM_LINES) {
                gLineFilter = (hit == HIT_LINE_PILL_BASE) ? -1 : (hit - HIT_LINE_PILL_BASE - 1);
                gLinesScrollY = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (hit >= HIT_LINE_CARD_BASE && hit < HIT_LINE_CARD_BASE + NUM_LINES) {
                gLineFilter = hit - HIT_LINE_CARD_BASE;
                gLinesScrollY = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (hit >= HIT_GRAPH_PILL_BASE && hit <= HIT_GRAPH_PILL_BASE + NUM_LINES) {
                gGraphFilter = (hit == HIT_GRAPH_PILL_BASE) ? -1 : (hit - HIT_GRAPH_PILL_BASE - 1);
                gGraphScrollY = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            switch (hit) {
                case HIT_NAV_ROUTE: SwitchPage(PAGE_ROUTE); break;
                case HIT_NAV_LINES: gToastMsg[0] = '\0'; gLinesScrollY = 0; SwitchPage(PAGE_LINES); break;
                case HIT_NAV_MAP:   SwitchPage(PAGE_MAP);   break;
                case HIT_NAV_GRAPH: gGraphScrollY = 0; SwitchPage(PAGE_GRAPH); break;
                case HIT_BTN_SWAP: {
                    int sId = GetSelectedStationId(hComboStart);
                    int dId = GetSelectedStationId(hComboDest);
                    SelectStationById(hComboStart, dId);
                    SelectStationById(hComboDest,  sId);
                    memset(&gRoute, 0, sizeof(gRoute));
                    gRouteScrollY = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                }
                case HIT_MODE_BFS:
                    gPreferMinInterchange = 0;
                    memset(&gRoute, 0, sizeof(gRoute));
                    gRouteScrollY = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case HIT_MODE_INTERCHANGE:
                    gPreferMinInterchange = 1;
                    memset(&gRoute, 0, sizeof(gRoute));
                    gRouteScrollY = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case HIT_BTN_FIND:
                    RunRouteSearch();
                    break;
                case HIT_MAP_ZOOM_IN:
                    if (hMapCanvas) {
                        RECT mr; GetClientRect(hMapCanvas, &mr);
                        ZoomMapAtPoint(1.35, (mr.right - mr.left) / 2, (mr.bottom - mr.top) / 2);
                        SetFocus(hMapCanvas);
                    }
                    break;
                case HIT_MAP_ZOOM_OUT:
                    if (hMapCanvas) {
                        RECT mr; GetClientRect(hMapCanvas, &mr);
                        ZoomMapAtPoint(1.0 / 1.35, (mr.right - mr.left) / 2, (mr.bottom - mr.top) / 2);
                        SetFocus(hMapCanvas);
                    }
                    break;
                case HIT_MAP_RESET:
                    ResetMapView();
                    if (hMapCanvas) SetFocus(hMapCanvas);
                    break;
                case HIT_MAP_FULL: {
                    gFullMapMode = !gFullMapMode;
                    RECT rc; GetClientRect(hwnd, &rc);
                    ComputeLayout(rc.right - rc.left, rc.bottom - rc.top);
                    ApplyChildPositions();
                    InvalidateRect(hwnd, NULL, FALSE);
                    if (hMapCanvas) SetFocus(hMapCanvas);
                    break;
                }
                default: break;
            }
            break;
        }

        case WM_RBUTTONDOWN: {
            if (gActivePage == PAGE_LINES && gLineFilter >= 0) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                int hit = HitTest(pt);
                if (hit >= HIT_STATION_BASE) {
                    int stId = hit - HIT_STATION_BASE;
                    if (stId >= 0 && stId < metro.numStations) {
                        SelectStationById(hComboDest, stId);
                        memset(&gRoute, 0, sizeof(gRoute));
                        gRouteScrollY = 0;
                        snprintf(gToastMsg, sizeof(gToastMsg), "Destination set to: %s - open Route Finder & click Find Route",
                                 metro.stations[stId].name);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
            break;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (gActivePage == PAGE_MAP && hMapCanvas != NULL) {
                return SendMessage(hMapCanvas, WM_MOUSEWHEEL, wParam, lParam);
            } else if (gActivePage == PAGE_ROUTE && gRouteMaxScrollY > 0) {
                gRouteScrollY -= (delta > 0 ? 58 : -58);
                if (gRouteScrollY < 0) gRouteScrollY = 0;
                if (gRouteScrollY > gRouteMaxScrollY) gRouteScrollY = gRouteMaxScrollY;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            } else if (gActivePage == PAGE_LINES && gLinesMaxScrollY > 0) {
                gLinesScrollY -= (delta > 0 ? 64 : -64);
                if (gLinesScrollY < 0) gLinesScrollY = 0;
                if (gLinesScrollY > gLinesMaxScrollY) gLinesScrollY = gLinesMaxScrollY;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            } else if (gActivePage == PAGE_GRAPH && gGraphMaxScrollY > 0) {
                gGraphScrollY -= (delta > 0 ? 64 : -64);
                if (gGraphScrollY < 0) gGraphScrollY = 0;
                if (gGraphScrollY > gGraphMaxScrollY) gGraphScrollY = gGraphMaxScrollY;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            break;
        }

        case WM_DESTROY: {
            if (gMapImage != NULL) { GdipDisposeImage(gMapImage); gMapImage = NULL; }
            if (hFontCombo) DeleteObject(hFontCombo);
            freeGraph(&metro);
            PostQuitMessage(0);
            break;
        }

        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    if (lpCmdLine != NULL && strstr(lpCmdLine, "--map") != NULL) {
        gStartInMapMode = 1;
    }

    GdiplusStartupInput gdipInput;
    memset(&gdipInput, 0, sizeof(gdipInput));
    gdipInput.GdiplusVersion = 1;
    GdiplusStartup(&gGdiplusToken, &gdipInput, NULL);

    WNDCLASSA wc = {0};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = "MetroPlannerWindowClass";
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    if (!RegisterClassA(&wc)) { GdiplusShutdown(gGdiplusToken); return 0; }

    WNDCLASSA mapWc = {0};
    mapWc.style         = CS_DBLCLKS;
    mapWc.lpfnWndProc   = MapCanvasProc;
    mapWc.hInstance     = hInstance;
    mapWc.lpszClassName = "MetroMapCanvasClass";
    mapWc.hCursor       = LoadCursor(NULL, IDC_HAND);
    mapWc.hbrBackground = NULL;
    if (!RegisterClassA(&mapWc)) { GdiplusShutdown(gGdiplusToken); return 0; }

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winW = 1160;
    int winH = 710;
    if (winW > screenW - 40) winW = screenW - 40;
    if (winH > screenH - 60) winH = screenH - 60;

    HWND hwnd = CreateWindowExA(
        0,
        "MetroPlannerWindowClass",
        "MetroGraph - Delhi Metro Complete Network Planner (262 Stations, 11 Lines)",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        (screenW - winW) / 2, (screenH - winH) / 2, winW, winH,
        NULL, NULL, hInstance, NULL
    );

    if (hwnd == NULL) { GdiplusShutdown(gGdiplusToken); return 0; }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {0};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    GdiplusShutdown(gGdiplusToken);
    return (int)msg.wParam;
}
