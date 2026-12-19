#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wtsapi32.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <random>
#include <thread>
#include <string>
#include <algorithm>
#include "core.h"

constexpr UINT WM_TRAY=WM_APP+1, WM_FAILURE=WM_APP+2;
constexpr ULONG_PTR INPUT_MARKER=0x4155434C;
constexpr int ID_TOGGLE=1, ID_STOP=2, ID_SLIDER=101, ID_CPS=102, ID_HOT=103, ID_START=104, ID_TRAYCHECK=105, ID_OPEN=201, ID_TRAYTOGGLE=202, ID_EXIT=203;
struct Handle { HANDLE h{}; explicit Handle(HANDLE x=nullptr):h(x){} ~Handle(){if(h) CloseHandle(h);} Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete; };
struct Engine {
 HWND window; Handle wake{CreateEventW(nullptr,FALSE,FALSE,nullptr)}; Handle timer; std::thread worker; std::mutex mutex; bool active=false, quitting=false; int cps=25; std::atomic<unsigned long long> count{0};
 explicit Engine(HWND w):window(w) {
  // The high-resolution flag is supported on recent Windows 10; older versions fall back.
  timer.h=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
  if(!timer.h) timer.h=CreateWaitableTimerW(nullptr,FALSE,nullptr);
  if(wake.h && timer.h) worker=std::thread(&Engine::run,this);
 }
 ~Engine(){ {std::lock_guard lock(mutex); quitting=true; active=false;} if(wake.h) SetEvent(wake.h); if(worker.joinable()) worker.join(); }
 bool ready() const {return worker.joinable();}
 void set_active(bool value){std::lock_guard lock(mutex); active=value && ready(); SetEvent(wake.h);}
 bool is_active(){std::lock_guard lock(mutex); return active;}
 void set_cps(int value){std::lock_guard lock(mutex); cps=value; SetEvent(wake.h);}
 void run(){
  using namespace std::chrono; auto deadline=core::clock::now(); bool was_active=false; int last_cps=0;
  std::mt19937 rng(static_cast<unsigned>(GetTickCount64() ^ GetCurrentProcessId())); std::uniform_int_distribution<unsigned> jitter(750,1250);
  for(;;){
   std::unique_lock lock(mutex);
   if(quitting) return;
   if(!active){was_active=false; lock.unlock(); WaitForSingleObject(wake.h,INFINITE); continue;}
   auto now=core::clock::now();
   if(!was_active || cps!=last_cps){deadline=now; was_active=true; last_cps=cps;}
   if(now>=deadline){
    INPUT inputs[2]{}; inputs[0].type=INPUT_MOUSE; inputs[0].mi.dwFlags=MOUSEEVENTF_LEFTDOWN; inputs[0].mi.dwExtraInfo=INPUT_MARKER; inputs[1].type=INPUT_MOUSE; inputs[1].mi.dwFlags=MOUSEEVENTF_LEFTUP; inputs[1].mi.dwExtraInfo=INPUT_MARKER;
    UINT sent=SendInput(2,inputs,sizeof(INPUT));
    if(sent!=2){ if(sent==1) SendInput(1,&inputs[1],sizeof(INPUT)); active=false; lock.unlock(); PostMessageW(window,WM_FAILURE,0,0); continue; }
    ++count; now=core::clock::now(); auto nominal=core::period(cps); auto interval=core::random_interval(cps,jitter(rng)); deadline=core::next_random_deadline(deadline,now,interval,nominal);
   }
   auto ns=duration_cast<nanoseconds>(deadline-core::clock::now()).count();
   LARGE_INTEGER due{}; due.QuadPart=-std::max<long long>(1,(ns+99)/100);
   if(!SetWaitableTimer(timer.h,&due,0,nullptr,nullptr,FALSE)){active=false; lock.unlock(); PostMessageW(window,WM_FAILURE,1,0); continue;}
   lock.unlock(); HANDLE waits[]={wake.h,timer.h}; WaitForMultipleObjects(2,waits,FALSE,INFINITE);
  }
 }
};
struct App {
 HWND window{},status{},edit{},slider{},hot{},start{},check{},counter{},feedback{}; HFONT font{},big{},section{},smallFont{}; HBRUSH background{},field{}; bool dark=true; HICON icon{}; UINT taskbar{}; NOTIFYICONDATAW tray{}; Engine* engine{};
 int cps=25; UINT key=VK_F6, mods=0; bool emergency=false,toggle_registered=false,session_notifications=false,capturing=false,tray_added=false,updating=false; int toggle_id=ID_TOGGLE; std::wstring path; WNDPROC oldHot{},oldStart{},oldCheck{};
 ~App(){delete engine; if(font) DeleteObject(font); if(big) DeleteObject(big); if(section) DeleteObject(section); if(smallFont) DeleteObject(smallFont); if(background) DeleteObject(background); if(field) DeleteObject(field);}
 void settings_path(){wchar_t* local=nullptr; if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_CREATE,nullptr,&local))){path=local; CoTaskMemFree(local); path+=L"\\AutoClick"; CreateDirectoryW(path.c_str(),nullptr); path+=L"\\settings.ini";}}
 int read_int(const wchar_t* name,int fallback){wchar_t buf[64]{}; GetPrivateProfileStringW(L"AutoClick",name,L"",buf,64,path.c_str()); if(!buf[0]) return fallback; wchar_t* end=nullptr; long n=wcstol(buf,&end,10); if(*end || end==buf || n<0 || n>100000) return fallback; return static_cast<int>(n);}
 void load(){if(path.empty()) return; int n=read_int(L"CPS",25); cps=core::valid_cps(n)?n:25; unsigned k=read_int(L"Key",VK_F6),m=read_int(L"Modifiers",0); if(core::valid_key(k,m)){key=k;mods=m;}}
 void save(){if(path.empty()) return; auto put=[&](const wchar_t* k,int v){auto s=std::to_wstring(v); WritePrivateProfileStringW(L"AutoClick",k,s.c_str(),path.c_str());}; put(L"CPS",cps);put(L"Key",key);put(L"Modifiers",mods);put(L"MinimizeToTray",Button_GetCheck(check)==BST_CHECKED?1:0);}
 std::wstring hotname(UINT k,UINT m){std::wstring s; if(m&MOD_CONTROL)s+=L"Ctrl + "; if(m&MOD_ALT)s+=L"Alt + "; if(m&MOD_SHIFT)s+=L"Shift + "; UINT scan=MapVirtualKeyW(k,MAPVK_VK_TO_VSC); LONG l=static_cast<LONG>(scan<<16); if(k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN||k==VK_INSERT||k==VK_DELETE||k==VK_HOME||k==VK_END||k==VK_PRIOR||k==VK_NEXT||k==VK_DIVIDE) l|=1<<24; wchar_t buf[80]{}; if(GetKeyNameTextW(l,buf,80)) s+=buf; else s+=L"Key"; return s;}
 void message(const wchar_t* s){SetWindowTextW(feedback,s);}
 void tray_update(){if(!tray_added)return; tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE; tray.hIcon=icon; tray.uCallbackMessage=WM_TRAY; wcscpy_s(tray.szTip,engine&&engine->is_active()?L"AutoClick — ACTIVE":L"AutoClick — INACTIVE"); Shell_NotifyIconW(NIM_MODIFY,&tray);}
 void add_tray(){tray={};tray.cbSize=sizeof(tray);tray.hWnd=window;tray.uID=1;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;tray.uCallbackMessage=WM_TRAY;tray.hIcon=icon;wcscpy_s(tray.szTip,L"AutoClick — INACTIVE");tray_added=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE; if(tray_added){tray.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&tray);} }
 void refresh(){bool on=engine&&engine->is_active(); auto text=[](HWND h,const std::wstring& value){wchar_t old[256]{};GetWindowTextW(h,old,256);if(value!=old)SetWindowTextW(h,value.c_str());}; text(status,on?L"ACTIVE":L"INACTIVE"); text(start,on?L"STOP CLICKING":L"START CLICKING"); auto label=L"Change hotkey    "+hotname(key,mods); text(hot,capturing?L"Press shortcut  •  Esc to cancel":label); auto c=L"Session clicks     "+std::to_wstring(engine?engine->count.load():0);text(counter,c);tray_update();}
 void set_active(bool on){if(on && (!emergency || !toggle_registered || !session_notifications || !engine->ready())){message(L"Cannot start: a required shortcut or timer is unavailable.");return;} engine->set_active(on);message(L"");refresh();}
 bool register_toggle(UINT k,UINT m){return RegisterHotKey(window,toggle_id,m|MOD_NOREPEAT,k)!=FALSE;}
 void replace_hotkey(UINT k,UINT m){capturing=false; if(!core::valid_key(k,m)){message(L"Choose a valid key other than Ctrl+Shift+F12.");refresh();return;} if(k==key&&m==mods){message(L"Shortcut unchanged.");refresh();return;}
  // Register the new combination under a temporary ID before releasing the old one.
  int temp=toggle_id==ID_TOGGLE?3:ID_TOGGLE; if(!RegisterHotKey(window,temp,m|MOD_NOREPEAT,k)){message(L"Shortcut unavailable. Choose another; the previous shortcut remains active.");refresh();return;}
  UnregisterHotKey(window,toggle_id); toggle_id=temp; key=k;mods=m;toggle_registered=true;save();message(L"Shortcut updated."); refresh(); }
 void frequency(int n,bool update_edit=true){if(!core::valid_cps(n)){message(L"Enter a whole number from 1 to 100.");return;} cps=n;engine->set_cps(n);updating=true;auto s=std::to_wstring(n);if(update_edit)SetWindowTextW(edit,s.c_str());SendMessageW(slider,TBM_SETPOS,TRUE,n);updating=false;save();message(L"");}
};
static App* app;
LRESULT CALLBACK HotProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){if(app && app->capturing && msg==WM_KEYDOWN){UINT k=static_cast<UINT>(wp);if(k==VK_ESCAPE){app->capturing=false;app->message(L"Shortcut change cancelled.");app->refresh();return 0;} if(k==VK_CONTROL||k==VK_SHIFT||k==VK_MENU)return 0; UINT m=0;if(GetKeyState(VK_CONTROL)&0x8000)m|=MOD_CONTROL;if(GetKeyState(VK_MENU)&0x8000)m|=MOD_ALT;if(GetKeyState(VK_SHIFT)&0x8000)m|=MOD_SHIFT;app->replace_hotkey(k,m);return 0;} if(app && app->capturing && msg==WM_SYSKEYDOWN){return HotProc(h,WM_KEYDOWN,wp,lp);} return CallWindowProcW(app->oldHot,h,msg,wp,lp);}
LRESULT CALLBACK StartProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){if((msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_LBUTTONDBLCLK) && static_cast<ULONG_PTR>(GetMessageExtraInfo())==INPUT_MARKER)return 0;return CallWindowProcW(app->oldStart,h,msg,wp,lp);}
// Keep the native auto-checkbox behavior and accessibility, but draw its text
// explicitly on the dark surface rather than relying on the current theme.
LRESULT CALLBACK CheckProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(app->dark && msg==WM_PAINT){
  PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT bounds{};GetClientRect(h,&bounds);FillRect(dc,&bounds,app->background);
  int dpi=static_cast<int>(GetDpiForWindow(h));int box=MulDiv(15,dpi,96);int gap=MulDiv(9,dpi,96);int y=(bounds.bottom-bounds.top-box)/2;
  RECT mark{bounds.left,y,bounds.left+box,y+box};UINT state=DFCS_BUTTONCHECK;
  if(Button_GetCheck(h)==BST_CHECKED)state|=DFCS_CHECKED;
  if(!IsWindowEnabled(h))state|=DFCS_INACTIVE;
  if(SendMessageW(h,BM_GETSTATE,0,0)&BST_PUSHED)state|=DFCS_PUSHED;
  DrawFrameControl(dc,&mark,DFC_BUTTON,state);
  wchar_t label[256]{};GetWindowTextW(h,label,256);RECT text=bounds;text.left=mark.right+gap;
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,IsWindowEnabled(h)?RGB(245,248,250):RGB(180,190,200));
  HFONT f=reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0));HGDIOBJ old=SelectObject(dc,f);
  DrawTextW(dc,label,-1,&text,DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_END_ELLIPSIS);SelectObject(dc,old);
  if(GetFocus()==h && !(SendMessageW(h,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){RECT focus=text;InflateRect(&focus,-1,-2);DrawFocusRect(dc,&focus);}
  EndPaint(h,&ps);return 0;
 }
 return CallWindowProcW(app->oldCheck,h,msg,wp,lp);
}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* title,DWORD style,int x,int y,int w,int h,int id){UINT dpi=GetDpiForWindow(parent); auto scale=[dpi](int v){return MulDiv(v,static_cast<int>(dpi),96);}; HWND c=CreateWindowExW(0,cls,title,WS_CHILD|WS_VISIBLE|style,scale(x),scale(y),scale(w),scale(h),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(app->font),TRUE);return c;}
LRESULT CALLBACK Proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_CREATE){app->window=w; app->settings_path();app->load(); app->icon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1)); SendMessageW(w,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(app->icon));SendMessageW(w,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(app->icon));
  HIGHCONTRASTW hc{sizeof(hc)}; if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON))app->dark=false;
  app->background=CreateSolidBrush(RGB(24,27,32));app->field=CreateSolidBrush(RGB(38,42,49));
  if(app->dark){BOOL enabled=TRUE;DwmSetWindowAttribute(w,DWMWA_USE_IMMERSIVE_DARK_MODE,&enabled,sizeof(enabled));}
  NONCLIENTMETRICSW n{sizeof(n)};SystemParametersInfoW(SPI_GETNONCLIENTMETRICS,sizeof(n),&n,0);app->font=CreateFontIndirectW(&n.lfMessageFont);
  auto dpi=static_cast<int>(GetDpiForWindow(w)); n.lfMessageFont.lfWeight=FW_SEMIBOLD;n.lfMessageFont.lfHeight=-MulDiv(23,dpi,96);app->big=CreateFontIndirectW(&n.lfMessageFont);
  n.lfMessageFont.lfHeight=-MulDiv(14,dpi,96);app->section=CreateFontIndirectW(&n.lfMessageFont);
  n.lfMessageFont.lfWeight=FW_NORMAL;n.lfMessageFont.lfHeight=-MulDiv(13,dpi,96);app->smallFont=CreateFontIndirectW(&n.lfMessageFont);
  auto title=control(w,L"STATIC",L"AUTOCLICK",0,28,22,220,29,0);SendMessageW(title,WM_SETFONT,reinterpret_cast<WPARAM>(app->big),TRUE);
  auto sub=control(w,L"STATIC",L"DESKTOP CLICKING UTILITY",0,29,54,230,18,301);SendMessageW(sub,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  app->status=control(w,L"STATIC",L"INACTIVE",SS_RIGHT,296,32,116,22,0);SendMessageW(app->status,WM_SETFONT,reinterpret_cast<WPARAM>(app->section),TRUE);
  auto speed=control(w,L"STATIC",L"CLICK SPEED",0,28,110,240,22,0);SendMessageW(speed,WM_SETFONT,reinterpret_cast<WPARAM>(app->section),TRUE);
  auto hint=control(w,L"STATIC",L"Clicks per second",0,28,134,220,20,302);SendMessageW(hint,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  app->edit=control(w,L"EDIT",L"25",WS_TABSTOP|WS_BORDER|ES_NUMBER|ES_AUTOHSCROLL|ES_CENTER,340,117,72,27,ID_CPS);SendMessageW(app->edit,EM_SETLIMITTEXT,3,0);SendMessageW(app->edit,WM_SETFONT,reinterpret_cast<WPARAM>(app->section),TRUE);
  app->slider=control(w,TRACKBAR_CLASSW,L"Click speed",WS_TABSTOP|TBS_HORZ|TBS_NOTICKS,24,165,392,32,ID_SLIDER);SendMessageW(app->slider,TBM_SETRANGE,TRUE,MAKELPARAM(1,100));if(app->dark)SetWindowTheme(app->slider,L"",L"");
  auto minlabel=control(w,L"STATIC",L"1 CPS",0,28,203,80,18,303);SendMessageW(minlabel,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  auto maxlabel=control(w,L"STATIC",L"100 CPS",SS_RIGHT,332,203,80,18,304);SendMessageW(maxlabel,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  auto shortcut=control(w,L"STATIC",L"GLOBAL SHORTCUT",0,28,244,300,22,0);SendMessageW(shortcut,WM_SETFONT,reinterpret_cast<WPARAM>(app->section),TRUE);
  app->hot=control(w,L"BUTTON",L"Change hotkey    F6",WS_TABSTOP|(app->dark?BS_OWNERDRAW:BS_PUSHBUTTON),28,273,384,38,ID_HOT);app->oldHot=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(app->hot,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(HotProc)));
  app->start=control(w,L"BUTTON",L"START CLICKING",WS_TABSTOP|(app->dark?BS_OWNERDRAW:BS_DEFPUSHBUTTON),28,330,384,46,ID_START);SendMessageW(app->start,WM_SETFONT,reinterpret_cast<WPARAM>(app->section),TRUE);
  app->oldStart=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(app->start,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(StartProc)));
  app->check=control(w,L"BUTTON",L"Minimize to system tray",WS_TABSTOP|BS_AUTOCHECKBOX,28,394,384,24,ID_TRAYCHECK);app->oldCheck=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(app->check,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(CheckProc)));Button_SetCheck(app->check,app->read_int(L"MinimizeToTray",1)==1?BST_CHECKED:BST_UNCHECKED);
  app->counter=control(w,L"STATIC",L"Session clicks     0",0,28,430,384,20,0);
  auto emergency=control(w,L"STATIC",L"EMERGENCY STOP     Ctrl + Shift + F12",0,28,459,384,20,305);SendMessageW(emergency,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  app->feedback=control(w,L"STATIC",L"",0,28,486,384,38,306);SendMessageW(app->feedback,WM_SETFONT,reinterpret_cast<WPARAM>(app->smallFont),TRUE);
  app->engine=new Engine(w); app->engine->set_cps(app->cps);app->frequency(app->cps); app->emergency=RegisterHotKey(w,ID_STOP,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,VK_F12)!=FALSE;app->toggle_registered=app->register_toggle(app->key,app->mods);if(!app->toggle_registered && (app->key!=VK_F6||app->mods)){app->key=VK_F6;app->mods=0;app->toggle_registered=app->register_toggle(app->key,app->mods);} if(!app->emergency||!app->toggle_registered||!app->engine->ready())app->message(L"Required shortcut or timer unavailable. Close the conflicting app and restart.");
  app->taskbar=RegisterWindowMessageW(L"TaskbarCreated");app->add_tray();app->session_notifications=WTSRegisterSessionNotification(w,NOTIFY_FOR_THIS_SESSION)!=FALSE;if(!app->session_notifications)app->message(L"Session lock monitoring unavailable. Restart AutoClick.");SetTimer(w,1,250,nullptr);app->refresh();return 0; }
 if(app && msg==app->taskbar){app->tray_added=false;app->add_tray();app->refresh();return 0;}
 switch(msg){
 case WM_ERASEBKGND: if(app->dark){RECT r;GetClientRect(w,&r);FillRect(reinterpret_cast<HDC>(wp),&r,app->background);return 1;}break;
 case WM_PAINT: if(app->dark){PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);int dpi=static_cast<int>(GetDpiForWindow(w));auto sc=[dpi](int v){return MulDiv(v,dpi,96);};RECT accent{sc(28),sc(83),sc(72),sc(86)};HBRUSH cyan=CreateSolidBrush(RGB(0,190,225));FillRect(dc,&accent,cyan);DeleteObject(cyan);RECT rule{sc(72),sc(84),sc(412),sc(85)};HBRUSH line=CreateSolidBrush(RGB(54,59,67));FillRect(dc,&rule,line);DeleteObject(line);EndPaint(w,&ps);return 0;}break;
 case WM_CTLCOLORSTATIC: if(app->dark){HDC dc=reinterpret_cast<HDC>(wp);HWND c=reinterpret_cast<HWND>(lp);SetBkColor(dc,RGB(24,27,32));int id=GetDlgCtrlID(c);COLORREF color=RGB(235,240,244);if(id>=301 && id<=305)color=RGB(194,205,214);if(id==306)color=RGB(255,193,120);if(c==app->status)color=app->engine&&app->engine->is_active()?RGB(0,209,232):RGB(194,205,214);SetTextColor(dc,color);return reinterpret_cast<LRESULT>(app->background);}break;
 case WM_CTLCOLOREDIT: if(app->dark){HDC dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,RGB(242,246,249));SetBkColor(dc,RGB(38,42,49));return reinterpret_cast<LRESULT>(app->field);}break;
 case WM_DRAWITEM: if(app->dark && (wp==ID_START || wp==ID_HOT)){
  auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);bool primary=wp==ID_START;bool pressed=(d->itemState&ODS_SELECTED)!=0;bool active=app->engine&&app->engine->is_active();
  COLORREF bg=primary?(active?RGB(55,63,72):RGB(0,190,225)):RGB(38,42,49);if(pressed)bg=primary?RGB(0,145,177):RGB(54,60,68);
  HBRUSH brush=CreateSolidBrush(bg);FillRect(d->hDC,&d->rcItem,brush);DeleteObject(brush);
  if(!primary){HBRUSH border=CreateSolidBrush(RGB(74,82,92));FrameRect(d->hDC,&d->rcItem,border);DeleteObject(border);}
  wchar_t label[256]{};GetWindowTextW(d->hwndItem,label,256);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,primary&&(!active||pressed)?RGB(8,22,27):RGB(245,248,250));HFONT f=reinterpret_cast<HFONT>(SendMessageW(d->hwndItem,WM_GETFONT,0,0));HGDIOBJ old=SelectObject(d->hDC,f);RECT r=d->rcItem;DrawTextW(d->hDC,label,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_END_ELLIPSIS);SelectObject(d->hDC,old);
  if(d->itemState&ODS_FOCUS){RECT focus=d->rcItem;InflateRect(&focus,-4,-4);DrawFocusRect(d->hDC,&focus);}return TRUE;
 }break;
 case WM_NOTIFY: if(app->dark && reinterpret_cast<NMHDR*>(lp)->hwndFrom==app->slider && reinterpret_cast<NMHDR*>(lp)->code==NM_CUSTOMDRAW){
  auto d=reinterpret_cast<NMCUSTOMDRAW*>(lp);if(d->dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYITEMDRAW;
  if(d->dwDrawStage==CDDS_ITEMPREPAINT && (d->dwItemSpec==TBCD_CHANNEL || d->dwItemSpec==TBCD_THUMB)){
   RECT r=d->rc; if(d->dwItemSpec==TBCD_CHANNEL){int mid=(r.top+r.bottom)/2;int thick=std::max(1,MulDiv(2,static_cast<int>(GetDpiForWindow(w)),96));r.top=mid-thick;r.bottom=mid+thick;HBRUSH b=CreateSolidBrush(RGB(70,78,88));FillRect(d->hdc,&r,b);DeleteObject(b);r.right=r.left+MulDiv(r.right-r.left,app->cps-1,99);b=CreateSolidBrush(RGB(0,190,225));FillRect(d->hdc,&r,b);DeleteObject(b);}
   else {HBRUSH b=CreateSolidBrush(RGB(0,207,235));HGDIOBJ old=SelectObject(d->hdc,b);HGDIOBJ pen=SelectObject(d->hdc,GetStockObject(NULL_PEN));Ellipse(d->hdc,r.left,r.top,r.right,r.bottom);SelectObject(d->hdc,pen);SelectObject(d->hdc,old);DeleteObject(b);}return CDRF_SKIPDEFAULT;
  }
 }break;
 case WM_HOTKEY: if(wp==ID_STOP){app->set_active(false);app->message(L"Emergency stop activated.");}else if(wp==static_cast<WPARAM>(app->toggle_id) && !app->capturing)app->set_active(!app->engine->is_active());return 0;
 case WM_COMMAND: switch(LOWORD(wp)){
  case ID_START: app->set_active(!app->engine->is_active());break;
  case ID_HOT: app->capturing=true;app->message(L"Press a key with optional Ctrl, Alt or Shift. Esc cancels.");app->refresh();SetFocus(app->hot);break;
  case ID_TRAYCHECK: app->save();break;
  case ID_CPS: if(HIWORD(wp)==EN_CHANGE&&!app->updating){wchar_t text[16]{};GetWindowTextW(app->edit,text,16);wchar_t* end;long v=wcstol(text,&end,10);if(*text && !*end && core::valid_cps(static_cast<int>(v)))app->frequency(static_cast<int>(v),false);else app->message(L"Enter a whole number from 1 to 100.");}break;
  case ID_OPEN: ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);break;
  case ID_TRAYTOGGLE:app->set_active(!app->engine->is_active());break;
  case ID_EXIT: DestroyWindow(w);break;
 } return 0;
 case WM_HSCROLL: if(reinterpret_cast<HWND>(lp)==app->slider)app->frequency(static_cast<int>(SendMessageW(app->slider,TBM_GETPOS,0,0)));return 0;
 case WM_TRAY: if(LOWORD(lp)==WM_LBUTTONDBLCLK || LOWORD(lp)==NIN_SELECT){ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);}else if(LOWORD(lp)==WM_CONTEXTMENU){POINT p;GetCursorPos(&p);HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,ID_OPEN,L"Open AutoClick");AppendMenuW(m,MF_STRING,ID_TRAYTOGGLE,app->engine->is_active()?L"Stop Clicking":L"Start Clicking");AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,ID_EXIT,L"Exit");SetForegroundWindow(w);TrackPopupMenu(m,TPM_RIGHTBUTTON,p.x,p.y,0,w,nullptr);DestroyMenu(m);PostMessageW(w,WM_NULL,0,0);}return 0;
 case WM_SIZE: if(wp==SIZE_MINIMIZED && Button_GetCheck(app->check)==BST_CHECKED){if(app->tray_added)ShowWindow(w,SW_HIDE);else app->message(L"Tray unavailable; window remains minimized.");}return 0;
 case WM_WTSSESSION_CHANGE: if(wp==WTS_SESSION_LOCK){app->set_active(false);app->message(L"Stopped because the Windows session was locked.");}return 0;
 case WM_POWERBROADCAST: if(wp==PBT_APMSUSPEND){app->set_active(false);app->message(L"Stopped because the computer is suspending.");}return TRUE;
 case WM_FAILURE: app->refresh();app->message(wp?L"Timer failed. Restart AutoClick.":L"Input failed. Check Windows permissions and the target application.");return 0;
 case WM_TIMER: app->refresh();return 0;
 case WM_CLOSE: DestroyWindow(w);return 0;
 case WM_DESTROY: KillTimer(w,1); app->engine->set_active(false);delete app->engine;app->engine=nullptr;UnregisterHotKey(w,app->toggle_id);UnregisterHotKey(w,ID_STOP);WTSUnRegisterSessionNotification(w);if(app->tray_added)Shell_NotifyIconW(NIM_DELETE,&app->tray);PostQuitMessage(0);return 0;
 }return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){Handle single(CreateMutexW(nullptr,TRUE,L"Local\\AutoClick.SingleInstance"));if(!single.h)return 1;if(GetLastError()==ERROR_ALREADY_EXISTS){MessageBoxW(nullptr,L"AutoClick is already running. Open it from the taskbar or system tray.",L"AutoClick",MB_OK|MB_ICONINFORMATION);return 0;} INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_BAR_CLASSES};InitCommonControlsEx(&cc);App state;app=&state;WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=Proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.lpszClassName=L"AutoClickMain";RegisterClassExW(&wc);int dpi=static_cast<int>(GetDpiForSystem());RECT r{0,0,MulDiv(440,dpi,96),MulDiv(535,dpi,96)};AdjustWindowRectEx(&r,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,FALSE,0);HWND w=CreateWindowExW(0,wc.lpszClassName,L"AutoClick",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);if(!w)return 1;ShowWindow(w,show);UpdateWindow(w);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}return static_cast<int>(m.wParam);}
