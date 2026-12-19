#include "audio.h"
#include "install.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <fstream>
#include <cwctype>

Engine engine;
HWND win,apps,action,refresh,route,config,knobs[4];
HFONT normal,bold,captionFont,title;
HBRUSH field;
bool active=false,native=false,registered=false;
constexpr int W=680,H=514;
constexpr COLORREF bg=RGB(29,28,34), panel=RGB(46,45,53), black=RGB(19,18,24),
    fieldColor=RGB(60,59,68), ink=RGB(236,238,240), muted=RGB(174,179,184),
    accent=RGB(192,147,255), orange=RGB(255,174,88),grid=RGB(55,49,65);
COLORREF neon(int col){
    float t=clamp(col/63.f,0.f,1.f);
    if(t<.5f)return RGB(143+224*t,92-28*t,255-106*t);
    return RGB(255,78+224*(t-.5f),202-264*(t-.5f));
}
struct Source {HWND hwnd;DWORD pid;wstring label;};
vector<Source> sources;
BOOL CALLBACK collect(HWND h,LPARAM data){
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(!pid||!IsWindowVisible(h)||h==GetShellWindow())return TRUE;
    auto style=GetWindowLongPtr(h,GWL_EXSTYLE);
    if((style&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))||
       (GetWindow(h,GW_OWNER)&&!(style&WS_EX_APPWINDOW)))return TRUE;
    DWORD cloak=0;
    if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloak,sizeof cloak))&&cloak)return TRUE;
    wchar_t text[512]{},cls[128]{};
    GetClassName(h,cls,128);
    if(!wcscmp(cls,L"PCFFT")||!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW")||!wcscmp(cls,L"Shell_TrayWnd"))return TRUE;
    if(!GetWindowText(h,text,512))return TRUE;
    wstring label=text;
    if(all_of(label.begin(),label.end(),[](wchar_t c){return iswspace(c)!=0;}))return TRUE;
    auto& found=*reinterpret_cast<vector<Source>*>(data);
    found.push_back({h,pid,label});
    return TRUE;
}
int selected(){return int(SendMessage(apps,CB_GETCURSEL,0,0));}
void listApps(){
    int old=selected();
    Source last=old>=0&&old<int(sources.size())?sources[old]:Source{};
    vector<Source> items{{nullptr,0,L"Tout le PC"}};
    EnumWindows(collect,(LPARAM)&items);
    sort(items.begin()+1,items.end(),[](auto& a,auto& b){return _wcsicmp(a.label.c_str(),b.label.c_str())<0;});
    SendMessage(apps,WM_SETREDRAW,FALSE,0);
    SendMessage(apps,CB_RESETCONTENT,0,0);
    sources=move(items);
    int index=0;
    for(int i=0;i<int(sources.size());i++){
        auto& item=sources[i];
        SendMessage(apps,CB_ADDSTRING,0,(LPARAM)item.label.c_str());
        if(item.hwnd==last.hwnd&&item.pid==last.pid)index=i;
    }
    SendMessage(apps,CB_SETCURSEL,index,0);
    SendMessage(apps,WM_SETREDRAW,TRUE,0);
    InvalidateRect(apps,nullptr,TRUE);
}
void box(HDC dc,int x,int y,int w,int h,COLORREF c){
    if(w<=0||h<=0)return;
    RECT r{x,y,x+w,y+h};SetDCBrushColor(dc,c);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(HDC dc,int x,int y,int w,int h,const wstring& s,HFONT font,COLORREF c,UINT align=DT_LEFT){
    RECT r{x,y,x+w,y+h};
    auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);
    DrawText(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
    SelectObject(dc,old);
}
HWND widget(const wchar_t* type,const wchar_t* text,int x,int y,int w,int h,DWORD style,int id){
    HWND c=CreateWindow(type,text,WS_CHILD|WS_VISIBLE|WS_TABSTOP|style,x,y,w,h,win,(HMENU)(INT_PTR)id,GetModuleHandle(nullptr),nullptr);
    SendMessage(c,WM_SETFONT,(WPARAM)normal,TRUE);return c;
}
HWND button(const wchar_t* text,int x,int y,int w,int h,int id){
    return widget(L"BUTTON",text,x,y,w,h,BS_OWNERDRAW,id);
}
void toggle(bool on){
    active=on;
    for(HWND c:{apps,route,config,refresh})EnableWindow(c,!on);
    SetWindowText(action,on?L"Arrêter":L"Démarrer");
    InvalidateRect(win,nullptr,FALSE);
}
void start(){
    int i=selected();
    if(i<0||i>=int(sources.size()))return;
    auto src=sources[i];
    DWORD pid=0;
    if(i&&(!GetWindowThreadProcessId(src.hwnd,&pid)||pid!=src.pid||!IsWindowVisible(src.hwnd))){
        listApps();MessageBox(win,L"Cette fenêtre a été fermée. Choisis une autre source.",L"PC FFT",MB_OK);return;
    }
    engine.stop();toggle(true);engine.live=true;
    engine.worker=thread(&Engine::run,&engine,Settings{src.pid,native});
}
int values[4]={0,63,12,180};
constexpr int lo[]={0,0,-24,0},hi[]={63,63,48,1000};
const wchar_t* names[]={L"Fréquence basse",L"Fréquence haute",L"Gain",L"Chute"};
void adjust(int k,int val){
    if(k==0)val=min(val,values[1]);
    if(k==1)val=max(val,values[0]);
    values[k]=clamp(val,lo[k],hi[k]);
    engine.low=values[0];engine.high=values[1];engine.gain=values[2];engine.fall=values[3];
    InvalidateRect(knobs[k],nullptr,FALSE);
    InvalidateRect(win,nullptr,FALSE);
}
wstring reading(int k){
    int v=values[k];
    if(k>=2)return to_wstring(v)+(k==2?L" dB":L" ms");
    double hz=20*pow(1000.,(v+k)/64.);
    wchar_t t[32];
    if(hz>=1000)swprintf_s(t,L"%.1f kHz",hz/1000);else swprintf_s(t,L"%.0f Hz",hz);
    return t;
}
LRESULT CALLBACK slider(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR k,DWORD_PTR){
    RECT r;GetClientRect(h,&r);
    switch(m){
    case WM_GETDLGCODE:return DLGC_WANTARROWS;
    case WM_LBUTTONDOWN:SetFocus(h);SetCapture(h);[[fallthrough]];
    case WM_MOUSEMOVE:
        if(GetCapture()==h)adjust(int(k),lo[k]+int(round((short(LOWORD(l))-3.)*(hi[k]-lo[k])/max(1L,r.right-6))));
        return 0;
    case WM_LBUTTONUP:if(GetCapture()==h)ReleaseCapture();return 0;
    case WM_KEYDOWN:
        if(w==VK_HOME||w==VK_END)adjust(int(k),w==VK_HOME?lo[k]:hi[k]);
        if(w==VK_LEFT||w==VK_DOWN||w==VK_RIGHT||w==VK_UP)
            adjust(int(k),values[k]+(w==VK_LEFT||w==VK_DOWN?-1:1)*(k==3?10:1));
        return 0;
    case WM_SETFOCUS:case WM_KILLFOCUS:InvalidateRect(h,nullptr,FALSE);break;
    case WM_ERASEBKGND:return 1;
    case WM_PRINTCLIENT:case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=m==WM_PRINTCLIENT?(HDC)w:BeginPaint(h,&ps);
        int width=r.right,x=(width-6)*(values[k]-lo[k])/(hi[k]-lo[k]);
        box(dc,0,0,width,r.bottom,panel);
        label(dc,0,0,width-90,22,names[k],normal,ink);
        label(dc,width-90,0,90,22,reading(int(k)),bold,k%2?orange:accent,DT_RIGHT);
        box(dc,0,30,width,6,black);for(int i=0;i<x+3;i++)box(dc,i,30,1,6,neon((int(k)%2)*32+i*32/width));
        box(dc,x,25,6,16,GetFocus()==h?orange:ink);
        if(m==WM_PAINT)EndPaint(h,&ps);return 0;}
    }
    return DefSubclassProc(h,m,w,l);
}
LRESULT CALLBACK sourcePaint(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_PAINT||m==WM_PRINT||m==WM_PRINTCLIENT){
        PAINTSTRUCT ps;
        auto dc=m==WM_PAINT?BeginPaint(h,&ps):(HDC)w;
        RECT r;GetClientRect(h,&r);
        box(dc,0,0,r.right,r.bottom,fieldColor);
        int i=selected();
        if(i>=0&&i<int(sources.size()))label(dc,11,0,r.right-46,r.bottom,sources[i].label,normal,IsWindowEnabled(h)?ink:muted);
        for(int j=0;j<5;j++)box(dc,r.right-22+j,r.bottom/2-2+j,9-2*j,1,ink);
        if(GetFocus()==h)box(dc,0,r.bottom-2,r.right,2,accent);
        if(m==WM_PAINT)EndPaint(h,&ps);
        return 0;
    }
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_ENABLE)InvalidateRect(h,nullptr,FALSE);
    return DefSubclassProc(h,m,w,l);
}
void drawItem(DRAWITEMSTRUCT& d){
    auto dc=d.hDC;int w=d.rcItem.right-d.rcItem.left,h=d.rcItem.bottom-d.rcItem.top;
    bool down=d.itemState&ODS_SELECTED,off=d.itemState&ODS_DISABLED;
    if(d.CtlType==ODT_COMBOBOX){
        bool sel=down&&!(d.itemState&ODS_COMBOBOXEDIT);
        int x=d.rcItem.left,y=d.rcItem.top;
        box(dc,x,y,w,h,sel?accent:fieldColor);
        if(d.itemID<sources.size())label(dc,x+9,y,w-16,h,sources[d.itemID].label,normal,sel?black:ink);
        return;
    }
    bool primary=d.hwndItem==action,check=d.hwndItem==route;
    COLORREF color=primary?(active?orange:accent):fieldColor;
    if(down)color=primary?ink:grid;
    box(dc,0,0,w,h,color);
    if(primary&&!active&&!down)for(int x=0;x<w;x++){
        auto rgb=neon(63*x/w);
        box(dc,x,0,1,h,RGB((GetRValue(rgb)*2+255)/3,(GetGValue(rgb)*2+255)/3,(GetBValue(rgb)*2+255)/3));
    }
    wchar_t text[100];GetWindowText(d.hwndItem,text,100);
    if(check){
        box(dc,10,9,16,16,black);
        if(native){box(dc,13,12,10,10,accent);}
        label(dc,36,0,w-42,h,text,normal,off?muted:ink);
    }else label(dc,0,0,w,h,text,primary?bold:normal,primary?black:(off?muted:ink),DT_CENTER);
    if(d.itemState&ODS_FOCUS)box(dc,0,h-2,w,2,primary?ink:accent);
}
void draw(HDC dc){
    HDC mem=CreateCompatibleDC(dc);
    HBITMAP bmp=CreateCompatibleBitmap(dc,W,H);
    auto old=SelectObject(mem,bmp);
    Spectrum s;float v;wstring msg;
    {lock_guard lock(engine.guard);s=engine.display;v=engine.level;msg=engine.message;}
    if(!active){s={};v=0;}
    box(mem,0,0,W,H,bg);
    box(mem,0,0,W,46,panel);
    DrawIconEx(mem,13,7,(HICON)GetClassLongPtr(win,GCLP_HICON),32,32,0,nullptr,DI_NORMAL);
    label(mem,52,0,100,46,L"PC FFT",title,ink);
    label(mem,146,1,190,46,L"44,1 kHz    /    Stéréo",normal,muted);
    label(mem,340,0,302,46,msg,bold,active?accent:ink,DT_RIGHT);
    box(mem,652,19,8,8,active?accent:muted);
    label(mem,16,50,128,40,L"Source",bold,ink);
    box(mem,16,98,648,180,black);
    int low=values[0],high=values[1];
    box(mem,34+9*low,113,9*(high-low+1),132,RGB(35,28,46));
    for(int i=0;i<=4;i++)box(mem,34,113+33*i,576,1,grid);
    for(int i=0;i<=6;i++){
        int x=34+i*96;
        box(mem,x,113,1,132,grid);
        const wchar_t* hz[]={L"20 Hz",L"63",L"200",L"630",L"2 k",L"6,3 k",L"20 kHz"};
        label(mem,x-(i==6?46:25),248,58,25,hz[i],captionFont,muted,DT_CENTER);
    }
    for(int j=0;j<64;j++){
        bool in=j>=low&&j<=high;
        int x=35+9*j,y=245-int(s.bands[j]*130);
        box(mem,x,y-1,7,246-y,in?neon(j):muted);
        if(y<240)box(mem,x,y-1,7,2,in?RGB(255,218,248):ink);
    }
    for(int i=0;i<33;i++){
        box(mem,633,242-i*4,15,3,i<v*33?(neon(i*2)):grid);
    }
    label(mem,620,248,42,25,to_wstring(int(v*100))+L"%",captionFont,ink,DT_CENTER);
    box(mem,16,282,648,139,panel);
    label(mem,30,283,150,28,L"Spectre",bold,ink);
    label(mem,160,283,489,28,L"Réglages de l’affichage uniquement",captionFont,muted,DT_RIGHT);
    label(mem,16,424,110,40,L"Sortie",bold,ink);
    label(mem,16,470,445,34,registered?L"PC FFT ASIO   /   2 canaux   /   512 échantillons":L"Active ASIO pour utiliser External FFT dans Resolume.",normal,muted);
    BitBlt(dc,0,0,W,H,mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_COMMAND:
        if(LOWORD(w)==1){if(active){engine.stop();toggle(false);}else start();}
        if(LOWORD(w)==5)InvalidateRect(apps,nullptr,FALSE);
        if(LOWORD(w)==2)listApps();
        if(LOWORD(w)==3){
            setup(win);registered=installed();native=registered;
            SetWindowText(config,registered?L"Retirer ASIO":L"Activer ASIO");
            InvalidateRect(route,nullptr,TRUE);InvalidateRect(win,nullptr,FALSE);
        }
        if(LOWORD(w)==4){
            if(!registered)MessageBox(win,L"Active d’abord le pilote ASIO.",L"PC FFT",MB_OK);
            else {native=!native;InvalidateRect(route,nullptr,TRUE);}
        }
        return 0;
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,fieldColor);return (LRESULT)field;
    case WM_MEASUREITEM:reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=28;return TRUE;
    case WM_DRAWITEM:drawItem(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:{
        if(active&&!engine.live){engine.stop();toggle(false);}
        if(active&&!IsIconic(h)){RECT r{0,0,W,278};InvalidateRect(h,&r,FALSE);}
        return 0;}
    case WM_PRINTCLIENT:case WM_PAINT:{PAINTSTRUCT ps;auto dc=m==WM_PRINTCLIENT?(HDC)w:BeginPaint(h,&ps);draw(dc);if(m==WM_PAINT)EndPaint(h,&ps);return 0;}
    case WM_DESTROY:engine.stop();PostQuitMessage(0);return 0;
    }
    return DefWindowProc(h,m,w,l);
}
int test(){
    ofstream log("test.txt");
    Analyzer a;
    for(int i=0;i<2048;i++)a.push(.5f*sinf(Analyzer::tau*47*i/2048));
    auto s=a.analyze(44100);
    bool ok=abs(s.peak(0,1)-.5f)<.001f&&s.peak(0,.35f)<.001f;
    log<<"FFT: "<<ok<<endl;
    for(DWORD pid:{DWORD(0),GetCurrentProcessId()}){
        engine.live=true;thread t(&Engine::run,&engine,Settings{pid,false});Sleep(500);
        log<<"capture pid "<<pid<<" active: "<<engine.live.load()<<endl;
        ok=ok&&engine.live;
        engine.live=false;t.join();
    }
    return !ok;
}
HFONT face(int size,int weight){
    return CreateFont(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR cmd,int){
    if(!wcscmp(cmd,L"--install")||!wcscmp(cmd,L"--remove"))return configure(!wcscmp(cmd,L"--remove"))?0:1;
    if(!wcscmp(cmd,L"--test"))return test();
    InitCommonControls();
    registered=installed();
    native=registered;
    normal=face(15,400);bold=face(15,600);captionFont=face(13,400);title=face(22,700);
    field=CreateSolidBrush(fieldColor);
    WNDCLASS c{};c.lpfnWndProc=proc;c.hInstance=inst;c.lpszClassName=L"PCFFT";
    c.hCursor=LoadCursor(nullptr,IDC_ARROW);
    c.hIcon=LoadIcon(inst,MAKEINTRESOURCE(1));
    RegisterClass(&c);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT r{0,0,W,H};AdjustWindowRect(&r,style,FALSE);
    win=CreateWindow(c.lpszClassName,L"PC FFT   /   Resolume",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
    if(!win)return 1;
    SendMessage(win,WM_SETICON,ICON_SMALL,(LPARAM)LoadImage(inst,MAKEINTRESOURCE(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    BOOL dark=TRUE;DwmSetWindowAttribute(win,20,&dark,sizeof dark);
    apps=widget(L"COMBOBOX",L"",100,54,440,345,CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL,5);
    SetWindowSubclass(apps,sourcePaint,1,0);
    SetWindowTheme(apps,L"DarkMode_CFD",nullptr);
    SendMessage(apps,CB_SETDROPPEDWIDTH,564,0);
    SendMessage(apps,CB_SETITEMHEIGHT,-1,28);
    refresh=button(L"Actualiser",546,54,118,32,2);listApps();
    for(int i=0;i<4;i++){
        knobs[i]=widget(L"STATIC",names[i],30+320*(i%2),312+51*(i/2),298,46,SS_NOTIFY,10+i);
        SetWindowSubclass(knobs[i],slider,i,0);
    }
    route=button(L"External FFT   /   PC FFT ASIO",100,427,440,34,4);
    config=button(registered?L"Retirer ASIO":L"Activer ASIO",546,427,118,34,3);
    action=button(L"Démarrer",475,469,189,36,1);
    if(!wcscmp(cmd,L"--check-ui")){
        ofstream log("ui-test.txt");
        bool ok=apps&&route&&config&&action&&refresh&&selected()==0;
        HWND sample=CreateWindowEx(0,L"STATIC",L"Test audio",WS_POPUP|WS_VISIBLE,-30000,-30000,0,0,nullptr,nullptr,inst,nullptr);
        HWND tool=CreateWindowEx(WS_EX_TOOLWINDOW,L"STATIC",L"Test tool",WS_POPUP|WS_VISIBLE,-30000,-30000,0,0,nullptr,nullptr,inst,nullptr);
        HWND hidden=CreateWindowEx(0,L"STATIC",L"Test hidden",WS_POPUP,-30000,-30000,0,0,nullptr,nullptr,inst,nullptr);
        listApps();
        bool found=false;
        for(auto& src:sources){
            if(src.hwnd==sample&&src.label==L"Test audio")found=true;
            if(src.hwnd&&(src.hwnd==tool||src.hwnd==hidden))ok=false;
        }
        log<<"fixture: "<<found<<" filters: "<<ok<<endl;
        ok=ok&&found;
        for(auto& src:sources)if(src.hwnd)ok=ok&&IsWindowVisible(src.hwnd)&&!src.label.empty()&&src.hwnd!=win;
        int i=int(sources.size())-1;auto id=sources[i].hwnd;
        SendMessage(apps,CB_SETCURSEL,i,0);listApps();
        ok=ok&&selected()>=0&&sources[selected()].hwnd==id;
        adjust(0,30);adjust(1,20);ok=ok&&values[1]==30;
        DestroyWindow(sample);DestroyWindow(tool);DestroyWindow(hidden);
        adjust(0,0);adjust(1,63);listApps();SendMessage(apps,CB_SETCURSEL,0,0);
        auto screen=GetDC(win),dc=CreateCompatibleDC(screen);
        BITMAPINFO bi{};auto& hdr=bi.bmiHeader;
        hdr.biSize=sizeof(hdr);hdr.biWidth=W;hdr.biHeight=-H;hdr.biPlanes=1;hdr.biBitCount=32;
        void* bits=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        auto old=SelectObject(dc,bmp);
        draw(dc);
        for(HWND child=GetWindow(win,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            RECT area;GetWindowRect(child,&area);MapWindowPoints(nullptr,win,(POINT*)&area,2);
            int save=SaveDC(dc);SetViewportOrgEx(dc,area.left,area.top,nullptr);
            SendMessage(child,WM_PRINT,(WPARAM)dc,PRF_CLIENT|PRF_NONCLIENT);
            RestoreDC(dc,save);
        }
        GdiFlush();
        BITMAPFILEHEADER f{};f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(hdr);f.bfSize=f.bfOffBits+4*W*H;
        ofstream pic("build/ui.bmp",ios::binary);
        pic.write((char*)&f,sizeof(f));pic.write((char*)&hdr,sizeof(hdr));pic.write((char*)bits,4*W*H);
        SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);ReleaseDC(win,screen);
        log<<"windows: "<<sources.size()-1<<" UI checks: "<<ok<<endl;
        DestroyWindow(win);return !ok;
    }
    SetTimer(win,1,33,nullptr);ShowWindow(win,SW_SHOW);
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0)if(!IsDialogMessage(win,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}
    for(auto font:{normal,bold,captionFont,title})DeleteObject(font);
    DeleteObject(field);return 0;
}





