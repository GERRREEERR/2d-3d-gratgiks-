#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")
#include <chrono>
#include <cmath>
#include <string>
#include "effects.hpp"

class Window {
    Pipeline& pipeline;
    const std::array<const IPixelEffect*,4>& effects;
    HWND hwnd=nullptr, combo=nullptr, slider=nullptr, label=nullptr, button=nullptr, status=nullptr, fpsSlider=nullptr, fpsLabel=nullptr;
    struct Control { HWND handle; int x,y,w,h; };
    std::vector<Control> controls;
    int mode=0, exposure=60, maxFps=60;
    bool paused=false;
    float t=.15f,fps=60;
    using Clock = std::chrono::steady_clock;
    Clock::time_point last;
    Clock::time_point nextFrame;
    bool resetPacing=true;

    // Создаёт элемент интерфейса и запоминает его положение.
    HWND add(const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int w,int h,int id=0) {
        HWND child=CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x,y,w,h,
                                  hwnd,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
        SendMessageW(child,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
        controls.push_back({child,x,y,w,h});
        return child;
    }
    // Размещает панель управления внизу окна.
    void layout() {
        RECT r; GetClientRect(hwnd,&r);
        for(auto c:controls) MoveWindow(c.handle,c.x,std::max(60L,r.bottom-75)+c.y,c.w,c.h,TRUE);
    }
    // Создаёт список режимов, ползунок, кнопку паузы и строку состояния.
    void create() {
        add(L"STATIC",L"Режим:",0,18,5,58,25);
        combo=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,76,0,185,140,101);
        for(auto name:{L"Motion Blur",L"Без эффекта",L"Буфер скоростей",L"Сравнение"})
            SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)name);
        add(L"STATIC",L"Выдержка:",0,280,5,78,25);
        slider=add(TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS|WS_TABSTOP,360,0,185,30,102);
        SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELPARAM(0,100));
        label=add(L"STATIC",L"",0,552,5,65,25);
        button=add(L"BUTTON",L"Пауза",BS_PUSHBUTTON|WS_TABSTOP,630,0,115,30,103);
        status=add(L"STATIC",L"",0,18,40,500,25);
        add(L"STATIC",L"Макс. FPS:",0,525,40,80,25);
        fpsSlider=add(TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS|WS_TABSTOP,605,35,135,30,104);
        SendMessageW(fpsSlider,TBM_SETRANGE,TRUE,MAKELPARAM(15,240));
        fpsLabel=add(L"STATIC",L"",0,745,40,100,25);
        setMaxFps(60);
        setMode(0);setExposure(60);layout();
        pipeline.draw(t,t);pipeline.process(*effects[mode],1.f/60,exposure/1000.f);
        last=std::chrono::steady_clock::now();

    }
    // Меняет силу размытия в миллисекундах.
    void setExposure(int value) {
        exposure=std::clamp(value,0,100);
        SendMessageW(slider,TBM_SETPOS,TRUE,exposure);
        SetWindowTextW(label,(std::to_wstring(exposure)+L" мс").c_str());
    }
    void setMaxFps(int value) {
        maxFps=std::clamp(value,15,240);
        resetPacing=true;
        SendMessageW(fpsSlider,TBM_SETPOS,TRUE,maxFps);
        SetWindowTextW(fpsLabel,maxFps==240?L"Без лимита":std::to_wstring(maxFps).c_str());
    }
    void setMode(int value) { mode=std::clamp(value,0,3);SendMessageW(combo,CB_SETCURSEL,mode,0); } // Выбирает один из четырёх эффектов.
    void togglePause() { paused=!paused;SetWindowTextW(button,paused?L"Продолжить":L"Пауза"); } // Останавливает или продолжает движение объектов.

    // Обновляет время, рассчитывает кадр и запрашивает перерисовку.
    void tick() {
        auto now=std::chrono::steady_clock::now();
        float realDt=std::chrono::duration<float>(now-last).count();last=now;
        float dt=std::max(realDt,.0001f),old=t;
        if(!paused) t+=dt;
        auto a=std::chrono::steady_clock::now();
        pipeline.draw(t,old);
        auto b=std::chrono::steady_clock::now();
        pipeline.process(*effects[mode],dt,exposure/1000.f);
        auto c=std::chrono::steady_clock::now();
        auto ms=[](auto d){return int(std::chrono::duration<float,std::milli>(d).count()*10)/10.f;};
        fps=.92f*fps+.08f/std::max(.001f,realDt);
        std::wstring s=L"C++ / CPU   960 × 540   "+std::to_wstring(int(fps))+L" FPS   | Draw: "+std::to_wstring(int(ms(b-a)))+L" ms   Blur: "+std::to_wstring(int(ms(c-b)))+L" ms";
        static auto lastStatus=now;
        if(now-lastStatus>=std::chrono::milliseconds(250)) {SetWindowTextW(status,s.c_str());lastStatus=now;}
        RECT r;GetClientRect(hwnd,&r);r.bottom=std::max(0L,r.bottom-79);
        InvalidateRect(hwnd,&r,FALSE);
    }
    // Выводит готовый массив пикселей через GDI с сохранением пропорций.
    void paint() {
        PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
        RECT r;GetClientRect(hwnd,&r);
        RECT scene={0,0,r.right,std::max(0L,r.bottom-79)},strip={0,scene.bottom,r.right,r.bottom};
        
        float scale=std::max(0.f,std::min((r.right-32.f)/W,(scene.bottom-24.f)/H));
        int dw=int(W*scale),dh=int(H*scale);
        int x=(r.right-dw)/2,y=(scene.bottom-dh)/2;
        HBRUSH bg=CreateSolidBrush(RGB(17,23,32));
        RECT margins[]={{0,0,r.right,y},{0,y,x,y+dh},{x+dw,y,r.right,y+dh},{0,y+dh,r.right,scene.bottom}};
        for(auto& margin:margins) FillRect(dc,&margin,bg);
        DeleteObject(bg);
        BITMAPINFO info={};
        auto& h=info.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=W;h.biHeight=-H;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,(r.right-dw)/2,(scene.bottom-dh)/2,dw,dh,0,0,W,H,
                      pipeline.pixels().data(),&info,DIB_RGB_COLORS,SRCCOPY);
        FillRect(dc,&strip,(HBRUSH)(COLOR_BTNFACE+1));EndPaint(hwnd,&ps);
    }
    // Обрабатывает горячие клавиши, даже если фокус находится на ползунке.
    bool key(const MSG& m) {
        if(m.message!=WM_KEYDOWN) return false;
        if(m.wParam>='1' && m.wParam<='4') setMode(int(m.wParam-'1'));
        else if(m.wParam==VK_ESCAPE) DestroyWindow(hwnd);
        else if(m.wParam==VK_SPACE && m.hwnd!=button) {if(!(m.lParam&(1L<<30))) togglePause();}
        else if(m.wParam==VK_ADD || m.wParam==VK_OEM_PLUS) setExposure(exposure+5);
        else if(m.wParam==VK_SUBTRACT || m.wParam==VK_OEM_MINUS) setExposure(exposure-5);
        else return false;
        return true;
    }
    // Распределяет сообщения Windows между методами окна.
    LRESULT message(UINT msg,WPARAM wp,LPARAM lp) {
        switch(msg) {
        case WM_CREATE: create();return 0;
        case WM_SIZE: layout();InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_GETMINMAXINFO: ((MINMAXINFO*)lp)->ptMinTrackSize={880,490};return 0;
        case WM_COMMAND:
            if(LOWORD(wp)==101 && HIWORD(wp)==CBN_SELCHANGE) setMode(int(SendMessageW(combo,CB_GETCURSEL,0,0)));
            if(LOWORD(wp)==103 && HIWORD(wp)==BN_CLICKED) togglePause();
            return 0;
        case WM_HSCROLL: if((HWND)lp==slider) setExposure(int(SendMessageW(slider,TBM_GETPOS,0,0)));
            else if((HWND)lp==fpsSlider) setMaxFps(int(SendMessageW(fpsSlider,TBM_GETPOS,0,0)));return 0;
        case WM_TIMER: tick();return 0;
        case WM_PAINT: paint();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    // Связывает системный вызов WinAPI с конкретным экземпляром Window.
    static LRESULT CALLBACK callback(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        if(msg==WM_NCCREATE) {
            auto* self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->hwnd=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        return self?self->message(msg,wp,lp):DefWindowProcW(h,msg,wp,lp);
    }
public:
    Window(Pipeline& p,const std::array<const IPixelEffect*,4>& e):pipeline(p),effects(e){} // Получает готовый конвейер и набор эффектов.
    // Регистрирует окно и запускает цикл обработки сообщений.
    int run() {
        INITCOMMONCONTROLSEX init={sizeof(init),ICC_BAR_CLASSES};InitCommonControlsEx(&init);
        WNDCLASSW cls={};cls.lpfnWndProc=callback;cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpszClassName=L"MotionBlurCpp";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&cls)) return 1;
        hwnd=CreateWindowExW(0,cls.lpszClassName,L"Motion Blur — Frame Pacing",
             WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1010,690,
             nullptr,nullptr,cls.hInstance,this);
        if(!hwnd) return 1;
        ShowWindow(hwnd,SW_SHOW);UpdateWindow(hwnd);
        struct TimerResolution { bool active=timeBeginPeriod(1)==TIMERR_NOERROR; ~TimerResolution(){if(active) timeEndPeriod(1);} } timerResolution;
        MSG msg;
        for(;;) {
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
                if(msg.message==WM_QUIT) return 0;
                if(!key(msg)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
            }
            if(IsIconic(hwnd)) {WaitMessage();resetPacing=true;last=Clock::now();continue;}
            auto now=Clock::now();
            if(resetPacing) { nextFrame=now; resetPacing=false; }
            if(maxFps<240) {
                auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0/maxFps));
                if(now<nextFrame) {
                    auto remaining=nextFrame-now;
                    // Грубое ожидание, затем точное ожидание по QPC (steady_clock в MSVC).
                    if(remaining>std::chrono::milliseconds(2)) {
                        auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(remaining).count();
                        MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ms-1),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    } else {
                        while(Clock::now()<nextFrame) YieldProcessor();
                    }
                    continue;
                }
                // Абсолютный срок следующего кадра, без накопления ошибки округления.
                nextFrame+=period;
                if(nextFrame<=now) nextFrame=now+period;
            }
            tick(); UpdateWindow(hwnd);
        }
        return 0;
    }
};
#endif
