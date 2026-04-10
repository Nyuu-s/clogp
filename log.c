#include <basetsd.h>
#include <stdio.h>
#include <wchar.h>
#include <Windows.h>
#include <time.h>
#include <windowsx.h>
#include <wingdi.h>
#include <winnt.h>
#include <winuser.h>

#define MAX_PATH_LEN 150

#define MARGIN_LEFT     480
#define MARGIN_RIGHT    40
#define MARGIN_TOP      40
#define MARGIN_BOTTOM   60

#define DOT_RADIUS 4
#define NUM_POINTS 20

int WINAPI wWinMain(HINSTANCE hinstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow);
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

typedef struct {
    double x;
    double y;
} PlotPoint;

typedef struct VisibleRange{
    double xMin;
    double yMin;
    double xMax;
    double yMax;
    double factorIn;
    double factorOut;
} VisibleRange;

typedef struct Splitter{
    int width;
    int xpos;
    int ypos;
    int dragOffset;
    float length;
    BOOL isDragging;
} Splitter;

typedef struct StateView {
    RECT rc;
    int id;
} StateView;

typedef struct StateInfo{
    PlotPoint points[NUM_POINTS];
    VisibleRange plotViewRange;
    int numPoint;
    int plotL;
    int plotR;
    int plotT;
    int plotB;
    int plotW;
    int plotH;

    char* label_yaxis;
    char* label_xaxis;

    StateView* views;
    size_t viewCount;
    size_t viewCapacity;
    Splitter* viewSplitters;
    size_t splitterCount;
}StateInfo;

StateInfo* GetAppState(HWND hwnd);

void InitViews(StateInfo* pState, size_t amount){
    StateView* sv = (StateView*)malloc(sizeof(StateView)*amount);
    if(sv == NULL || amount <= 0){
        printf("Failed to allocate views");
        exit(1);
    }
    sv[0] = (StateView) {.id = 0, .rc=(RECT){.left =0, .right=1, .top=0, .bottom=1}};

    for (int i=1; i<amount; i++) {
        sv[i] = (StateView){.id=i, .rc=(RECT){0}};
    }
    pState->viewCapacity = amount;
    pState->viewCount=0;
}

void InitPlotViewRange(StateInfo* pState){
    double xMax = 0, yMax = 0;
    for(int i = 0; i < pState->numPoint; i++){
        if(pState->points[i].x > xMax) xMax = pState->points[i].x;
        if(pState->points[i].y > yMax) yMax = pState->points[i].y;
    }
    pState->plotViewRange.xMin = 0;
    pState->plotViewRange.xMax = xMax * 1.1;
    pState->plotViewRange.yMin = 0;
    pState->plotViewRange.yMax = yMax * 1.1;
    pState->plotViewRange.factorIn = 0.85;
    pState->plotViewRange.factorOut = 1.0;
}

void GenerateRandomPoints(StateInfo* pState){
    srand((unsigned)time(NULL));
    double t = 0.0;
    for (int i=0; i<NUM_POINTS; i++) {
        t += (rand() % 500 +100) /1000; // advance 0.1-0.6s
        pState->points[i].x = t;
        pState->points[i].y = (rand() %900) +100; //100 - 1000ms
    }
    pState->numPoint = NUM_POINTS;
}

inline StateInfo* GetAppState(HWND hwnd){
    LONG_PTR ptr = GetWindowLongPtr(hwnd, GWLP_USERDATA);
    StateInfo* pState = (StateInfo*)(ptr);
    return pState;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam){
    StateInfo* pState;
    if(uMsg == WM_CREATE){
        CREATESTRUCT* pCreate = (CREATESTRUCT*)(lParam);
        pState = (StateInfo*)(pCreate->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)pState);
    }else{
        pState = GetAppState(hwnd);
    }

    switch(uMsg){
        case WM_MOUSEWHEEL:{
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            BOOL isShift = (GET_KEYSTATE_WPARAM(wParam) & MK_SHIFT);
            double factor = (delta > 0) ? pState->plotViewRange.factorIn : pState->plotViewRange.factorOut / pState->plotViewRange.factorIn;
            
            POINT pt;
            pt.x = GET_X_LPARAM(lParam);
            pt.y = GET_Y_LPARAM(lParam);
            ScreenToClient(hwnd, &pt);

            RECT rc;
            GetClientRect(hwnd, &rc);
            int plotL = MARGIN_LEFT;
            int plotR = rc.right - MARGIN_RIGHT;
            int plotT = MARGIN_TOP;
            int plotB = rc.bottom - MARGIN_BOTTOM;
            int plotW = plotR - plotL;
            int plotH = plotB - plotT;
            if(isShift){
                double frac = (double)(plotB - pt.y) / plotH;
                if(frac <0.0) frac = 0.0;
                if(frac > 1.0) frac = 1.0;

                double pivot = pState->plotViewRange.yMin + frac * (pState->plotViewRange.yMax - pState->plotViewRange.yMin);
                pState->plotViewRange.yMin = pivot + (pState->plotViewRange.yMin - pivot) * factor;
                pState->plotViewRange.yMax = pivot + (pState->plotViewRange.yMin - pivot) * factor;

            }
            else{

                double frac = (double)(pt.x - plotL) / plotW;
                if(frac < 0.0) frac = 0.0;
                if(frac > 1.0) frac = 1.0;

                double pivot = pState->plotViewRange.xMin + frac * (pState->plotViewRange.xMax - pState->plotViewRange.xMin);
                pState->plotViewRange.xMin = pivot + (pState->plotViewRange.xMin - pivot) * factor;
                pState->plotViewRange.xMax = pivot + (pState->plotViewRange.xMax - pivot) * factor;
                
            }
            InvalidateRect(hwnd, NULL, TRUE);
            return 0;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            
            RECT rc;
            GetClientRect(hwnd, &rc);
            int W = rc.right;
            int H = rc.bottom;

            FillRect(hdc, &ps.rcPaint, (HBRUSH)(COLOR_WINDOW + 1));

            Splitter sp;
            RECT rcSplit;
            for(int i=0; i<pState->splitterCount; i++){
                sp = pState->viewSplitters[i];
                if(sp.xpos > 0){
                    rcSplit = (RECT) {sp.xpos, sp.ypos, sp.xpos + sp.width, rc.bottom * sp.length};
                }else{
                    rcSplit = (RECT) {sp.xpos, sp.ypos, rc.right * sp.length, sp.ypos + sp.width};
                }
                FillRect(hdc, &rcSplit, (HBRUSH)(COLOR_3DFACE+1));
            }
            int plotL = MARGIN_LEFT;
            int plotR = W - MARGIN_LEFT;
            int plotT = MARGIN_TOP;
            int plotB = H - MARGIN_BOTTOM;
            int plotW = plotR -plotL;
            int plotH = plotB-plotT;
            if(plotW < 10 || plotH < 10){
                EndPaint(hwnd, &ps);
            }
            HPEN axisPen = CreatePen(PS_SOLID, 2, RGB(0,0,0));
            HPEN oldPen = (HPEN)SelectObject(hdc, axisPen);

            MoveToEx(hdc, plotL, plotT, NULL);
            LineTo  (hdc, plotL, plotT);
            MoveToEx(hdc, plotL, plotB, NULL);
            LineTo  (hdc, plotR, plotB);
            SelectObject(hdc, oldPen);
            DeleteObject(axisPen);

            double xMin = pState->plotViewRange.xMin;
            double xMax = pState->plotViewRange.xMax;
            double yMin = pState->plotViewRange.yMin;
            double yMax = pState->plotViewRange.yMax;

            HBRUSH dotBrush = CreateSolidBrush(RGB(220,50,50));
            HBRUSH lineBrush = CreateSolidBrush(RGB(220,50,50));
            HPEN dotPen = CreatePen( PS_SOLID, 1, RGB(180,50,50));
            HPEN linePen = CreatePen( PS_SOLID, 1, RGB(180,50,50));

            SelectObject(hdc, dotBrush);
            SelectObject(hdc, dotPen);

            int points_in_view = 0;
            int prevx, prevy = 0;
            for(int i = 0; i<pState->numPoint; i++){
                int sx = plotL + (int)(plotW * (pState->points[i].x - xMin)/(xMax - xMin));
                int sy = plotB + (int)(plotH * (pState->points[i].y - yMin)/(yMax - yMin));
                if(sx > plotL && sx < plotR && sy < plotB && sy > plotT){
                    points_in_view++;
                    Ellipse(hdc, sx-DOT_RADIUS, sy-DOT_RADIUS,sx+DOT_RADIUS, sy+DOT_RADIUS);

                    SelectObject(hdc, lineBrush);
                    SelectObject(hdc, linePen);
                    MoveToEx(hdc, prevx, prevy, NULL);
                    if(prevx != 0 && prevy != 0){
                        LineTo(hdc, sx, sy);
                    }
                    prevx = sx > 0 ? sx : 0;
                    prevy = sy > 0 ? sy : 0;

                    SelectObject(hdc,dotBrush);
                    SelectObject(hdc, dotPen);
                }
            }

            SelectObject(hdc, oldPen);
            DeleteObject(dotBrush);
            DeleteObject(dotPen);
            DeleteObject(lineBrush);
            DeleteObject(linePen);
            SetBkMode(hdc, TRANSPARENT);
            SetTextAlign(hdc, TA_CENTER | TA_TOP);
            int numTicksX = 5;
            for(int i=0; i<= numTicksX; i++){
                double val = xMin + (yMax -yMin) * i / numTicksX;
                int sx = plotL + (int)(plotW * i)/(double)numTicksX;

                MoveToEx(hdc, sx, plotB, NULL);
                LineTo(hdc, sx, plotB+6);

                char buf[32];
                sprintf(buf ,"%.1fs", val);
                TextOutA(hdc, sx, plotB + 8, buf, (int)strlen(buf));
            }

            SetTextAlign(hdc, TA_RIGHT | TA_BASELINE);
            int numTicksY = points_in_view;
            for(int i=0; i<= numTicksY; i++){
                double val = yMin + (yMax -yMin) * i / numTicksY;
                int sy = plotB - (int)(plotH * i)/(double)numTicksY;

                MoveToEx(hdc, plotL - 6, sy, NULL);
                LineTo(hdc, plotL, sy);

                char buf[32];
                sprintf(buf ,"%.1f ms", val);
                TextOutA(hdc, plotL - 10, sy +5, buf, (int)strlen(buf));
            }

            SetTextAlign(hdc, TA_CENTER | TA_TOP);
            {
                const char* title = "Time (seconds)";
                TextOutA(hdc, plotL + plotW/2, plotB +35, title, (int)strlen(title));
            }
            HFONT vFont = CreateFontA(
                16, 0,
                900, 900,
                FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, 0, 0, 0,  0, "Segoe UI"
            );
            HFONT oldFont = (HFONT)SelectObject(hdc, vFont);
            SetTextAlign(hdc, TA_CENTER | TA_BOTTOM);
            {
                const char* title = "Elapsed (ms)";
                TextOutA(hdc, plotL+18, plotT +plotH/2, title, (int) strlen(title));
               SelectObject(hdc, oldFont);
               DeleteObject(vFont); 
            }
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_SETCURSOR:{
            if(LOWORD(lParam) == HTCLIENT){
                POINT pt;
                Splitter sp;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                for(int i =0; i< pState->splitterCount; i++){
                    sp = pState->viewSplitters[i];
                    if(pt.x >= sp.xpos && pt.x <= sp.width+sp.xpos){
                        SetCursor(LoadCursor(NULL, IDC_SIZEWE));
                        return TRUE;
                    }
                    if(pt.y >= sp.ypos && pt.y <= sp.ypos+sp.width){
                        SetCursor(LoadCursor(NULL, IDC_SIZENS));
                        return TRUE;
                    }
                } 
                SetCursor(LoadCursor(NULL, IDC_ARROW));
            }
            break;
        }
        case WM_DROPFILES:{
            HDROP hDrop = (HDROP)wParam;
            UINT count = DragQueryFileA(hDrop, 0xFFFFFFFF, NULL, 0);
            for(UINT i =0; i<count; i++){
                char path[MAX_PATH_LEN];
                DragQueryFileA(hDrop, i,path, sizeof(path));
                printf("%p path: %s\n", path, path);
            }
            DragFinish(hDrop);
            break;
        }
        case WM_CLOSE:{
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY:{
            PostQuitMessage(0);
            return 0;
        }
        default: return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 1;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow){
    const wchar_t CLASS_NAME[]  = L"Test window";
    WNDCLASS wc = {};
    StateInfo pState = {.label_xaxis="Timestamp", .label_yaxis="Log Line"};

    GenerateRandomPoints(&pState);
    InitPlotViewRange(&pState);
    InitViews(&pState, 3);

    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = (LPCSTR)CLASS_NAME;

    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(
        0,
        (LPCSTR)CLASS_NAME,
        (LPCSTR)"Lear prog windows",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT , CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,
        NULL,
        NULL,
        hInstance,
        &pState 
    );
    if(hwnd == NULL){
        return 0;
    }
    DragAcceptFiles(hwnd, TRUE);
    ShowWindow(hwnd, nCmdShow);

    MSG msg = { };
    while(GetMessage(&msg, NULL, 0, 0) > 0){
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

 
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    wWinMain(hInstance, hPrevInstance,  (LPWSTR) lpCmdLine, nCmdShow);
}