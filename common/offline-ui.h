// OneKeyBackup TW — keelungIT — MIT
// Native Win32 progress window shared by the x64 and x86 offline runners.
// It only observes: disk identification, imaging and commit logic stay in
// offline.cpp. All percentages come from a tool's output or from bytes that
// were actually copied or hashed; no timer ever advances a percentage.
#ifndef OKB_OFFLINE_UI_H
#define OKB_OFFLINE_UI_H
#include <windows.h>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "offline-progress.h"
namespace okbui {
using S=std::wstring;
using U=unsigned long long;
enum class Action{Unknown,Backup,Restore,Inventory};
enum class End{Running,Success,Failure,Destroyed,NoTask};
using okbprog::Choice;using okbprog::Work;
enum class Check{Waiting,Busy,Passed,Failed};

class Lock{CRITICAL_SECTION& c;public:explicit Lock(CRITICAL_SECTION& x):c(x){EnterCriticalSection(&c);}~Lock(){LeaveCriticalSection(&c);}Lock(const Lock&)=delete;Lock& operator=(const Lock&)=delete;};
struct Shared{
 Action action=Action::Unknown;End end=End::Running;Choice choice=Choice::None;
 S stage=L"正在準備離線環境",detail,headline;std::vector<S> summary;
 S sourceLabel=L"來源磁碟",source=L"正在確認…",targetLabel=L"目的地磁碟",target=L"正在確認…",file=L"尚在建立中…",check=L"待執行";
 Check checkState=Check::Waiting;
 bool operation=false;Work work=Work::Other;double percent=-1;okbprog::Eta eta;
 HANDLE child=0;unsigned sequence=0;U bytes=0;
 S heartbeat=L"程式已啟動，正在讀取狀態…";bool lively=true;
 U started=0,finished=0;int remaining=0;bool paused=false;
 S log,pendingLog;bool logReset=false;
};
static CRITICAL_SECTION guard,fileGuard; // guard: shared state. fileGuard: file polling.
static Shared state;
static std::atomic<bool> uiActive{false};
static std::atomic<bool> busy{true};
static HWND window=0;
static HANDLE choiceEvent=0,stopEvent=0;
static S watchPending,watchImage,watchFolder;static bool watching=false;
static const UINT WM_OKB_END=WM_APP+1,WM_OKB_EXIT=WM_APP+2;
static const size_t LOG_LIMIT=128*1024; // UTF-16 units = 256 KB

static double seconds(){return GetTickCount64()/1000.0;}
static bool active(){return uiActive;}
template<class F> static void change(F f){if(!uiActive)return;Lock l(guard);f(state);}

// ---- called by the worker ------------------------------------------------
static void setAction(Action a){change([&](Shared& s){s.action=a;if(a==Action::Restore){s.sourceLabel=L"來源映像";s.targetLabel=L"還原目的地";s.file=L"正在確認…";}});}
static void stage(int n,const S& title){change([&](Shared& s){s.stage=L"步驟 "+std::to_wstring(n)+L"/6："+title;s.detail.clear();s.percent=-1;s.eta.reset(seconds());});}
static void stageText(const S& title){change([&](Shared& s){s.stage=title;});}
static void check(Check c,const S& text){change([&](Shared& s){s.checkState=c;s.check=text;});}
static void disks(const S& source,const S& target){change([&](Shared& s){s.source=source;s.target=target;});}
static void fileText(const S& t){change([&](Shared& s){s.file=t;});}
static void begin(const S& detail,Work work=Work::Other){change([&](Shared& s){s.operation=true;s.work=work;s.detail=detail;s.percent=-1;s.bytes=0;s.sequence++;s.eta.reset(seconds());});}
static void percent(double p){change([&](Shared& s){
 if(s.percent>=0&&p<s.percent&&p>=s.percent-5)return; // transient repaint, not a new pass
 s.percent=p;s.eta.update(seconds(),p);});}
static void bytes(U done,U total){if(!uiActive)return;change([&](Shared& s){s.bytes=done;});if(total)percent(done>=total?100.0:100.0*(double)done/(double)total);}
static void end(){change([&](Shared& s){s.operation=false;s.work=Work::Other;s.child=0;s.percent=-1;s.bytes=0;s.sequence++;});}
struct Operation{explicit Operation(const S& d,Work work=Work::Other){begin(d,work);}~Operation(){end();}Operation(const Operation&)=delete;Operation& operator=(const Operation&)=delete;};
static void text(const S& line){change([&](Shared& s){
 s.log+=line;
 if(s.log.size()>LOG_LIMIT){size_t cut=s.log.find(L'\n',s.log.size()-LOG_LIMIT*3/4);s.log.erase(0,cut==S::npos?s.log.size()-LOG_LIMIT/2:cut+1);s.logReset=true;s.pendingLog.clear();}
 else if(!s.logReset)s.pendingLog+=line;});}
// Poll the growing image and the data disk. The system disk is deliberately
// never polled: opening it could disturb the exclusive lock used by format.
static void watch(const S& pending,const S& image,const S& folder){if(!uiActive)return;Lock l(fileGuard);watchPending=pending;watchImage=image;watchFolder=folder;watching=true;}
// After this returns no poll holds a handle, so rename/delete cannot collide.
static void unwatch(){if(!uiActive)return;Lock l(fileGuard);watching=false;}
static S leaf(const S& p){size_t n=p.find_last_of(L"\\/");return n==S::npos?p:p.substr(n+1);}
static S capacity(const S& folder,bool free){
 ULARGE_INTEGER f,t;if(!GetDiskFreeSpaceExW(folder.c_str(),&f,&t,0))return L"容量無法讀取";
 return free?L"可用空間 "+okbprog::formatBytes((double)f.QuadPart)+L" / 總容量 "+okbprog::formatBytes((double)t.QuadPart)
            :L"已使用 "+okbprog::formatBytes((double)(t.QuadPart-f.QuadPart))+L" / 總容量 "+okbprog::formatBytes((double)t.QuadPart);
}
// Used, total and free from one reading, so the three numbers always agree.
static S usage(const S& folder){
 ULARGE_INTEGER f,t;if(!GetDiskFreeSpaceExW(folder.c_str(),&f,&t,0))return L"容量無法讀取";
 return L"已使用 "+okbprog::formatBytes((double)(t.QuadPart-f.QuadPart))+L" / 總容量 "+okbprog::formatBytes((double)t.QuadPart)+L"｜可用空間 "+okbprog::formatBytes((double)f.QuadPart);
}
static DWORD CALLBACK copyProgress(LARGE_INTEGER total,LARGE_INTEGER done,LARGE_INTEGER,LARGE_INTEGER,DWORD,DWORD,HANDLE,HANDLE,LPVOID){bytes((U)done.QuadPart,(U)total.QuadPart);return PROGRESS_CONTINUE;}

// Shows the final state and blocks the worker until a button is pressed or the
// countdown ends. seconds=0 disables automatic restart completely.
static Choice finish(End e,const S& headline,const std::vector<S>& lines,int countdown){
 if(!uiActive)return Choice::None;
 change([&](Shared& s){s.end=e;s.headline=headline;s.summary=lines;s.remaining=countdown;s.finished=GetTickCount64();s.operation=false;s.child=0;});
 busy=false;PostMessageW(window,WM_OKB_END,0,0);
 U tick=GetTickCount64();
 for(;;){
  DWORD w=WaitForSingleObject(choiceEvent,200);
  if(!uiActive)return Choice::None;
  Lock l(guard);
  if(w==WAIT_OBJECT_0||state.choice!=Choice::None)return state.choice; // a click always beats the countdown
  U now=GetTickCount64();
  if(!countdown||state.paused){tick=now;continue;}
  if(now-tick>=1000){tick+=1000;if(--state.remaining<=0){state.choice=Choice::Reboot;return state.choice;}}
 }
}

// ---- child processes -----------------------------------------------------
typedef void* PseudoConsole;
struct PseudoApi{
 HRESULT (WINAPI* create)(COORD,HANDLE,HANDLE,DWORD,PseudoConsole*)=0;
 HRESULT (WINAPI* resize)(PseudoConsole,COORD)=0;
 void (WINAPI* close)(PseudoConsole)=0;
 BOOL (WINAPI* init)(LPPROC_THREAD_ATTRIBUTE_LIST,DWORD,DWORD,PSIZE_T)=0;
 BOOL (WINAPI* update)(LPPROC_THREAD_ATTRIBUTE_LIST,DWORD,DWORD_PTR,PVOID,SIZE_T,PVOID,PSIZE_T)=0;
 void (WINAPI* remove)(LPPROC_THREAD_ATTRIBUTE_LIST)=0;
 PseudoApi(){
  HMODULE k=GetModuleHandleW(L"kernel32.dll");
  create=(decltype(create))GetProcAddress(k,"CreatePseudoConsole");resize=(decltype(resize))GetProcAddress(k,"ResizePseudoConsole");
  close=(decltype(close))GetProcAddress(k,"ClosePseudoConsole");init=(decltype(init))GetProcAddress(k,"InitializeProcThreadAttributeList");
  update=(decltype(update))GetProcAddress(k,"UpdateProcThreadAttribute");remove=(decltype(remove))GetProcAddress(k,"DeleteProcThreadAttributeList");
 }
 bool ready()const{return create&&resize&&close&&init&&update&&remove;}
};
class Decoder{
 std::string held;bool utf;
 static S convert(const std::string& b,bool forceUtf){
  if(b.empty())return S();
  UINT cp=CP_UTF8;int n=MultiByteToWideChar(cp,forceUtf?0:MB_ERR_INVALID_CHARS,b.data(),(int)b.size(),0,0);
  if(n<=0){cp=CP_OEMCP;n=MultiByteToWideChar(cp,0,b.data(),(int)b.size(),0,0);}
  if(n<=0)return S();
  S o(n,0);MultiByteToWideChar(cp,0,b.data(),(int)b.size(),&o[0],n);return o;
 }
public:
 explicit Decoder(bool u):utf(u){}
 S add(const char* p,size_t n){
  for(size_t i=0;i<n;i++)if(p[i])held+=p[i];
  size_t cut=held.size();
  if(utf){
   size_t back=0;while(back<cut&&back<4&&((unsigned char)held[cut-1-back]&0xC0)==0x80)back++;
   if(back<cut){unsigned char c=(unsigned char)held[cut-1-back];size_t need=c>=0xF0?4:c>=0xE0?3:c>=0xC0?2:1;if(need>back+1)cut-=back+1;}
  }else{
   // CP950 trail bytes overlap ASCII, so only split at CR/LF once a high byte is held.
   bool ascii=true;for(char c:held)if((unsigned char)c>=0x80)ascii=false;
   if(!ascii){size_t e=held.find_last_of("\r\n");cut=e==std::string::npos?0:e+1;}
  }
  S o=convert(held.substr(0,cut),utf);held.erase(0,cut);return o;
 }
 S rest(){S o=convert(held,utf);held.clear();return o;}
};
struct PtyWait{HANDLE process;PseudoConsole console;void (WINAPI* close)(PseudoConsole);};
static DWORD WINAPI ptyWaiter(LPVOID p){PtyWait* w=(PtyWait*)p;WaitForSingleObject(w->process,INFINITE);w->close(w->console);CloseHandle(w->process);delete w;return 0;}
static void closeHandle(HANDLE& h){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=0;}

static bool startPty(const PseudoApi& api,const S& exe,S cmd,PROCESS_INFORMATION& pi,HANDLE& out,HANDLE& in,PseudoConsole& pc,S& why){
 HANDLE childIn=0,childOut=0;pc=0;auto failed=[&](const wchar_t* step){DWORD e=GetLastError();why=S(step)+L" error="+std::to_wstring(e);};
 if(!CreatePipe(&childIn,&in,0,0)){failed(L"CreatePipe");return false;}
 if(!CreatePipe(&out,&childOut,0,0)){failed(L"CreatePipe");closeHandle(childIn);closeHandle(in);return false;}
 COORD size;size.X=160;size.Y=50;HRESULT hr=api.create(size,childIn,childOut,0,&pc);
 closeHandle(childIn);closeHandle(childOut);
 bool ok=false;
 if(FAILED(hr)){wchar_t code[48];swprintf(code,48,L"CreatePseudoConsole hr=0x%08lX",(unsigned long)hr);why=code;}
 else{
  SIZE_T bytes=0;api.init(0,1,0,&bytes);std::vector<BYTE> memory(bytes?bytes:1);
  STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
  // The child takes its handles from the pseudo console. Only when our own output
  // is redirected must null handles be given, or it would write to that target.
  DWORD mode=0;if(!GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE),&mode))si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
  si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)memory.data();
  if(bytes&&api.init(si.lpAttributeList,1,0,&bytes)){
   const DWORD_PTR attribute=0x00020016; // PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
   if(api.update(si.lpAttributeList,0,attribute,pc,sizeof(pc),0,0)){
    ok=CreateProcessW(exe.c_str(),&cmd[0],0,0,FALSE,EXTENDED_STARTUPINFO_PRESENT,0,0,&si.StartupInfo,&pi)!=0;
    if(!ok)failed(L"CreateProcess");
   }else failed(L"UpdateProcThreadAttribute");
   api.remove(si.lpAttributeList);
  }else failed(L"InitializeProcThreadAttributeList");
 }
 if(!ok){closeHandle(out);if(pc)api.close(pc);pc=0;closeHandle(in);}
 return ok;
}
static bool startPipe(const S& exe,S cmd,PROCESS_INFORMATION& pi,HANDLE& out){
 SECURITY_ATTRIBUTES sa{sizeof(sa),0,TRUE};HANDLE childOut=0;
 if(!CreatePipe(&out,&childOut,&sa,512))return false;
 SetHandleInformation(out,HANDLE_FLAG_INHERIT,0);
 HANDLE none=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,0);
 STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=none;si.hStdOutput=childOut;si.hStdError=childOut;
 bool ok=CreateProcessW(exe.c_str(),&cmd[0],0,0,TRUE,CREATE_NO_WINDOW,0,0,&si,&pi)!=0;
 closeHandle(childOut);closeHandle(none);if(!ok)closeHandle(out);
 return ok;
}
// Runs a tool, streaming its output. Returns false only when it never started.
static bool runCaptured(const S& exe,const S& cmd,const std::function<void(double)>& onProgress,const std::function<void(const S&)>& onLine,DWORD& rc,bool allowPty=true,S why=L"not-an-imaging-tool"){
 static const PseudoApi api;
 PROCESS_INFORMATION pi{};HANDLE out=0,in=0;PseudoConsole pc=0;
 if(allowPty)why=L"conpty-unavailable";
 bool pty=allowPty&&api.ready()&&startPty(api,exe,cmd,pi,out,in,pc,why);
 if(!pty&&!startPipe(exe,cmd,pi,out))return false;
 CloseHandle(pi.hThread);
 change([&](Shared& s){s.child=pi.hProcess;s.sequence++;});
 if(onLine)onLine(okbprog::captureLine(pty,why)); // best effort, like tool output
 HANDLE waiter=0;
 if(pty){ // the waiter owns its own handle, so it can be left behind safely
  PtyWait* wait=new PtyWait{0,pc,api.close};
  if(DuplicateHandle(GetCurrentProcess(),pi.hProcess,GetCurrentProcess(),&wait->process,0,FALSE,DUPLICATE_SAME_ACCESS)){waiter=CreateThread(0,0,ptyWaiter,wait,0,0);if(!waiter)CloseHandle(wait->process);}
  if(!waiter)delete wait;
 }
 okbprog::Terminal terminal(pty?160:4096,pty?50:2,!pty);terminal.onPercent=onProgress;terminal.onLine=onLine;
 Decoder decoder(pty);bool exited=false;U exitTick=0;char buffer[512];
 for(;;){
  DWORD available=0,n=0;
  if(!PeekNamedPipe(out,0,0,0,&available,0))break;
  if(available){
   if(!ReadFile(out,buffer,available<sizeof(buffer)?available:(DWORD)sizeof(buffer),&n,0)||!n)break;
   terminal.feed(decoder.add(buffer,n));
   if(PeekNamedPipe(out,0,0,0,&available,0)&&!available)terminal.settle();
   continue;
  }
  if(exited){
   // Pipe: the tool is gone and nothing is left. Pseudo console: wait for its final flush.
   if(!pty||!waiter||GetTickCount64()-exitTick>10000)break;
   Sleep(20);continue;
  }
  if(WaitForSingleObject(pi.hProcess,40)==WAIT_OBJECT_0){exited=true;exitTick=GetTickCount64();}
 }
 terminal.feed(decoder.rest());terminal.finish();
 WaitForSingleObject(pi.hProcess,INFINITE);rc=1;GetExitCodeProcess(pi.hProcess,&rc);
 closeHandle(out);
 if(waiter){
  // The tool has already exited; a slow console host must not block the job.
  WaitForSingleObject(waiter,15000);CloseHandle(waiter);
 }else if(pty)api.close(pc);
 closeHandle(in);
 change([&](Shared& s){s.child=0;s.sequence++;});
 CloseHandle(pi.hProcess);
 // STATUS_DLL_INIT_FAILED: the loader stopped before main, so nothing was
 // executed and repeating through a plain pipe cannot duplicate work.
 if(pty&&rc==0xC0000142){if(onLine)onLine(L"Pseudo console unavailable; using pipe output.");return runCaptured(exe,cmd,onProgress,onLine,rc,false,L"conpty-child-init 0xC0000142");}
 return true;
}

// ---- once-per-second sampling of real activity ---------------------------
static DWORD WINAPI monitor(LPVOID){
 unsigned sequence=~0u;U io=0,base=0,cpu=0,lastBytes=0;double last=seconds(),quiet=last;
 for(;;){
  if(WaitForSingleObject(stopEvent,1000)==WAIT_OBJECT_0)return 0;
  {
   Lock l(fileGuard);
   if(watching){
    WIN32_FILE_ATTRIBUTE_DATA a;S size;
    auto length=[&]{return okbprog::formatBytes((double)(((U)a.nFileSizeHigh<<32)|a.nFileSizeLow));};
    if(GetFileAttributesExW(watchPending.c_str(),GetFileExInfoStandard,&a))size=length()+L"（新備份建立中，尚未完成確認）";
    else if(GetFileAttributesExW(watchImage.c_str(),GetFileExInfoStandard,&a))size=length()+L"（既有備份檔）";
    else size=L"尚在建立中…";
    S target=watchFolder+L"（"+capacity(watchFolder,true)+L"）";
    change([&](Shared& s){if(s.end==End::Running){s.file=size;s.target=target;}});
   }
  }
  Lock l(guard);
  if(state.end!=End::Running)continue;
  HANDLE p=state.child?state.child:GetCurrentProcess();
  IO_COUNTERS c{};FILETIME a,b,k,u;U nowIo=io,nowCpu=cpu;
  if(GetProcessIoCounters(p,&c))nowIo=c.ReadTransferCount+c.WriteTransferCount;
  if(GetProcessTimes(p,&a,&b,&k,&u))nowCpu=(((U)k.dwHighDateTime<<32)|k.dwLowDateTime)+(((U)u.dwHighDateTime<<32)|u.dwLowDateTime);
  double now=seconds(),dt=now-last;last=now;
  if(sequence!=state.sequence){
   sequence=state.sequence;base=state.child?0:nowIo;io=state.child?0:nowIo;cpu=state.child?0:nowCpu;lastBytes=0;quiet=now;
   if(!state.child){state.lively=true;state.heartbeat=L"程式正常運作中";cpu=nowCpu;continue;}
  }
  U moved=nowIo>io?nowIo-io:0,total=nowIo>base?nowIo-base:0;bool worked=nowCpu>cpu;
  if(!state.child&&state.bytes>lastBytes&&!moved){moved=state.bytes-lastBytes;total=state.bytes;}
  io=nowIo;cpu=nowCpu;lastBytes=state.bytes;
  if(moved&&dt>0){
   quiet=now;state.lively=true;
   state.heartbeat=L"程式正常運作中｜即時讀寫速率 "+okbprog::formatBytes(moved/dt)+L"/s（累計已處理 "+okbprog::formatBytes((double)total)+L"）";
  }else if(worked){
   quiet=now;state.lively=true;state.heartbeat=L"程式正常運作中（"+okbprog::activityText(state.work)+L"）";
  }else if(now-quiet<5){
   state.lively=true;state.heartbeat=L"程式執行中，等待磁碟回應…";
  }else{
   // Never claim activity that was not measured.
   state.lively=false;state.heartbeat=L"程式仍在執行，已 "+std::to_wstring((U)(now-quiet))+L" 秒沒有讀寫活動，請繼續等候，勿關閉電源";
  }
 }
}

// ---- window --------------------------------------------------------------
enum{ID_LOG=101,ID_REBOOT,ID_PAUSE,ID_SHUTDOWN,ID_COMMAND,ID_EDIT};
static const COLORREF PAPER=RGB(0xF6,0xF7,0xF5),WHITE=RGB(255,255,255),BORDER=RGB(0xDC,0xE2,0xDF),NAVY=RGB(0x14,0x2C,0x3A),INK=RGB(0x2B,0x40,0x4A),MUTED=RGB(0x52,0x65,0x6E),
 ACCENT=RGB(0x1B,0x6E,0x8A),GREEN=RGB(0x1B,0x6E,0x3A),GREEN_BG=RGB(0xE7,0xF5,0xEC),RED=RGB(0xB2,0x22,0x22),RED_BG=RGB(0xFD,0xEC,0xEC),AMBER=RGB(0x7A,0x4B,0x00),AMBER_BG=RGB(0xFF,0xF1,0xD0),TRACK=RGB(0xE4,0xEA,0xE8);
static double zoom=1;
static HFONT fontText=0,fontSmall=0,fontStage=0,fontBrand=0,fontPercent=0,fontLog=0;
static HWND buttons[5],edit=0;static bool expanded=false,endShown=false;static Choice shownChoice=Choice::None;
static double shownBar=0;static U noticeUntil=0;static unsigned frame=0;static int normalHeight=0;
static int px(double v){return (int)(v*zoom+0.5);}
static RECT box(double l,double t,double r,double b){RECT x{px(l),px(t),px(r),px(b)};return x;}
static int CALLBACK fontFound(const LOGFONTW*,const TEXTMETRICW*,DWORD,LPARAM p){*(bool*)p=true;return 0;}
static bool hasFont(const wchar_t* name){LOGFONTW f{};f.lfCharSet=DEFAULT_CHARSET;lstrcpynW(f.lfFaceName,name,LF_FACESIZE);bool ok=false;HDC d=GetDC(0);EnumFontFamiliesExW(d,&f,fontFound,(LPARAM)&ok,0);ReleaseDC(0,d);return ok;}
static HFONT font(const wchar_t* face,double size,int weight,DWORD pitch=DEFAULT_PITCH){return CreateFontW(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,pitch,face);}
static void loadFonts(){
 wchar_t path[MAX_PATH]={0};DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
 if(n&&n<MAX_PATH){S p=path;p=p.substr(0,p.find_last_of(L'\\')+1)+L"ui-font.ttf";AddFontResourceExW(p.c_str(),FR_PRIVATE,0);}
 const wchar_t* face=L"MS Shell Dlg";
 for(auto f:{L"OKBTW UI",L"Microsoft JhengHei UI",L"Microsoft JhengHei",L"MingLiU",L"PMingLiU"})if(hasFont(f)){face=f;break;}
 const wchar_t* fixed=face;
 for(auto f:{L"MingLiU",L"Consolas",L"Lucida Console",L"Courier New"})if(hasFont(f)){fixed=f;break;}
 fontText=font(face,15,FW_NORMAL);fontSmall=font(face,14,FW_NORMAL);fontStage=font(face,21,FW_BOLD);fontBrand=font(face,20,FW_BOLD);fontPercent=font(face,28,FW_BOLD);
 fontLog=font(fixed,13,FW_NORMAL,FIXED_PITCH|FF_MODERN);
}
static void fill(HDC d,const RECT& r,COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);}
static void rounded(HDC d,const RECT& r,int radius,COLORREF back,COLORREF line){
 HBRUSH b=CreateSolidBrush(back);HPEN p=CreatePen(PS_SOLID,1,line);HGDIOBJ x=SelectObject(d,b),y=SelectObject(d,p);
 RoundRect(d,r.left,r.top,r.right,r.bottom,radius,radius);SelectObject(d,x);SelectObject(d,y);DeleteObject(b);DeleteObject(p);
}
static void circle(HDC d,int x,int y,int r,COLORREF c){HBRUSH b=CreateSolidBrush(c);HGDIOBJ o=SelectObject(d,b),p=SelectObject(d,GetStockObject(NULL_PEN));Ellipse(d,x-r,y-r,x+r+1,y+r+1);SelectObject(d,o);SelectObject(d,p);DeleteObject(b);}
static void words(HDC d,const S& s,RECT r,HFONT f,COLORREF c,UINT flags=DT_LEFT){SelectObject(d,f);SetTextColor(d,c);SetBkMode(d,TRANSPARENT);DrawTextW(d,s.c_str(),(int)s.size(),&r,flags|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);}
static void strokes(HDC d,COLORREF c,int width,std::initializer_list<POINT> points,bool close=false){
 HPEN p=CreatePen(PS_SOLID,width,c);HGDIOBJ o=SelectObject(d,p);const POINT* q=points.begin();MoveToEx(d,q->x,q->y,0);
 for(size_t i=1;i<points.size();i++)LineTo(d,q[i].x,q[i].y);
 if(close)LineTo(d,q->x,q->y);
 SelectObject(d,o);DeleteObject(p);
}
// Drawn, not emoji: offline fonts have no colour glyphs.
static void icon(HDC d,End e,int x,int y,COLORREF c){
 int w=std::max(2,px(2)),a=px(8);
 if(e==End::Success||e==End::NoTask)strokes(d,c,w+1,{{x-a,y},{x-a/4,y+a*3/4},{x+a,y-a*3/4}});
 else if(e==End::Running){strokes(d,c,w,{{x,y-a},{x+a,y+a*3/4},{x-a,y+a*3/4}},true);strokes(d,c,w,{{x,y-a/3},{x,y+a/6}});strokes(d,c,w,{{x,y+a/2},{x,y+a/2+1}});}
 else{strokes(d,c,w+1,{{x-a*3/4,y-a*3/4},{x+a*3/4,y+a*3/4}});strokes(d,c,w+1,{{x+a*3/4,y-a*3/4},{x-a*3/4,y+a*3/4}});}
}
static bool compactLog(double height){return expanded&&height-518<110;}
static void paint(HDC d,int width,int height){
 Shared s;{Lock l(guard);s=state;}
 double W=width/zoom,H=height/zoom;RECT all{0,0,width,height};fill(d,all,PAPER);
 bool ok=s.end==End::Success||s.end==End::NoTask,bad=s.end==End::Failure||s.end==End::Destroyed;
 fill(d,box(0,0,W,58),NAVY);
 words(d,L"OneKeyBackup TW 一鍵備份還原",box(20,0,W-190,58),fontBrand,WHITE);
 S badge=s.end==End::NoTask?L"沒有待執行任務":ok?L"作業已完成":bad?L"作業失敗":s.action==Action::Backup?L"系統備份中":s.action==Action::Restore?L"系統還原中":s.action==Action::Inventory?L"裝置檢查中":L"準備中";
 RECT tag=box(W-166,14,W-20,44);rounded(d,tag,px(14),ok?GREEN:bad?RED:ACCENT,ok?GREEN:bad?RED:ACCENT);words(d,badge,tag,fontText,WHITE,DT_CENTER);
 COLORREF tone=ok?GREEN:bad?RED:AMBER;fill(d,box(0,58,W,96),ok?GREEN_BG:bad?RED_BG:AMBER_BG);icon(d,s.end,px(32),px(77),tone);
 S message=L"正在進行系統作業，請勿關閉電源或強制重新開機";
 if(s.choice!=Choice::None)message=okbprog::powerBanner(s.choice);
 else if(s.end==End::NoTask)message=L"沒有執行任何變更，可以安全返回 Windows";
 else if(ok)message=s.action==Action::Backup?L"備份完成！現在可以安全重新開機或關機":s.action==Action::Restore?L"還原完成！現在可以安全重新開機或關機":L"檢查完成！現在可以安全重新開機或關機";
 else if(bad)message=L"作業未完成，請先查看下方說明再決定後續操作";
 words(d,message,box(50,58,W-20,96),fontText,tone);

 rounded(d,box(16,106,W-16,316),px(10),WHITE,BORDER);
 if(s.end==End::Running){
  words(d,s.stage,box(32,114,W-32,146),fontStage,INK);
  words(d,s.detail,box(32,146,W-32,170),fontSmall,MUTED);
  RECT bar=box(32,178,W-176,204);rounded(d,bar,px(8),TRACK,TRACK);
  HRGN clip=CreateRoundRectRgn(bar.left,bar.top,bar.right+1,bar.bottom+1,px(8),px(8));SelectClipRgn(d,clip);
  int span=bar.right-bar.left;
  if(s.percent>=0){RECT f=bar;f.right=f.left+(int)(span*shownBar/100.0);fill(d,f,ACCENT);}
  else{ // waiting animation: a moving band carries no quantity
   int band=span/4,x=bar.left-band+(int)((U)frame*px(9)%(U)(span+band));
   for(int i=0;i<4;i++){RECT f=bar;f.left=x+band*i/4;f.right=x+band*(i+1)/4;static const COLORREF tones[4]={RGB(0xC5,0xDB,0xE1),RGB(0x93,0xBD,0xCA),RGB(0x5A,0x98,0xAC),ACCENT};fill(d,f,tones[i]);}
  }
  SelectClipRgn(d,0);DeleteObject(clip);
  words(d,s.percent>=0?okbprog::formatPercent(s.percent):S(L"準備中…"),box(W-170,170,W-32,212),s.percent>=0?fontPercent:fontStage,ACCENT,DT_RIGHT);
  bool notice=GetTickCount64()<noticeUntil;
  double pulse=(1+std::sin(frame*0.21))/2;COLORREF dot=s.lively?GREEN:RGB(0xC2,0x7A,0x00);
  circle(d,px(41),px(230),px(6+2*pulse),s.lively?RGB(0xBF,0xE3,0xCB):AMBER_BG);circle(d,px(41),px(230),px(4+1.5*pulse),dot);
  words(d,notice?S(L"作業進行中無法關閉視窗，請等待完成"):s.heartbeat,box(58,217,W-32,243),fontText,notice?RED:s.lively?GREEN:AMBER);
  fill(d,box(32,250,W-32,251),BORDER);
  U elapsed=(GetTickCount64()-s.started)/1000;double left=0;S eta;
  if(s.percent>=100)eta=L"本階段進度已達 100%，正在等待程式收尾";
  else if(s.eta.get(seconds(),left))eta=okbprog::formatEta(left)+L"（本階段）";
  else eta=L"計算中…（等待真實進度回報）";
  words(d,L"已執行時間："+okbprog::formatClock(elapsed),box(32,256,270,282),fontText,INK);
  words(d,L"預估剩餘時間："+eta,box(280,256,W-32,282),fontText,INK);
  if(s.percent<0&&s.work==Work::Capture)words(d,L"程式會先掃描所有檔案，這段時間沒有百分比屬正常現象，請耐心等候。",box(32,284,W-32,308),fontSmall,MUTED);
 }else{
  words(d,s.headline,box(32,114,W-32,148),fontStage,tone);
  double y=152;for(const S& line:s.summary){words(d,line,box(32,y,W-32,y+26),fontText,INK);y+=26;}
 }
 if(!compactLog(H)){
  rounded(d,box(16,326,W-16,456),px(10),WHITE,BORDER);
  const S* rows[4][2]={{&s.sourceLabel,&s.source},{&s.targetLabel,&s.target},{0,&s.file},{0,&s.check}};
  const wchar_t* labels[4]={0,0,L"備份檔案大小",L"完整性驗證狀態"};
  for(int i=0;i<4;i++){
   double y=334+i*28.5;if(i)fill(d,box(32,y,W-32,y+1),RGB(0xEE,0xF1,0xEF));
   words(d,rows[i][0]?*rows[i][0]:S(labels[i]),box(32,y,160,y+28),fontSmall,MUTED);
   COLORREF c=i<3?INK:s.checkState==Check::Passed?GREEN:s.checkState==Check::Failed?RED:s.checkState==Check::Busy?ACCENT:INK;
   words(d,*rows[i][1],box(166,y,W-32,y+28),fontText,c);
  }
 }
}
static void place(){
 if(!window)return;
 RECT r;GetClientRect(window,&r);double W=r.right/zoom,H=r.bottom/zoom;End e;{Lock l(guard);e=state.end;}
 struct Item{int index;double width;};Item show[4]={{0,164},{-1,0},{-1,0},{-1,0}};
 if(endShown){
  if(e==End::Destroyed){show[0]={4,262};show[1]={1,130};show[2]={0,164};}
  else if(e==End::NoTask){show[0]={1,286};show[1]={2,112};show[2]={0,164};}
  else{show[0]={1,286};show[1]={2,112};show[2]={3,128};show[3]={0,164};}
 }
 double x=16;bool visible[5]={};
 for(const Item& i:show){if(i.index<0)continue;visible[i.index]=true;RECT q=box(x,466,x+i.width,506);SetWindowPos(buttons[i.index],0,q.left,q.top,q.right-q.left,q.bottom-q.top,SWP_NOZORDER|SWP_NOACTIVATE);x+=i.width+10;}
 for(int i=0;i<5;i++)ShowWindow(buttons[i],visible[i]?SW_SHOWNA:SW_HIDE);
 RECT q=compactLog(H)?box(16,326,W-16,456):box(16,518,W-16,H-12);
 SetWindowPos(edit,0,q.left,q.top,q.right-q.left,std::max(1L,(long)(q.bottom-q.top)),SWP_NOZORDER|SWP_NOACTIVATE);ShowWindow(edit,expanded?SW_SHOWNA:SW_HIDE);
}
static void labels(){
 Shared s;{Lock l(guard);s.end=state.end;s.choice=state.choice;s.remaining=state.remaining;s.paused=state.paused;}
 if(s.choice!=shownChoice){ // clicked, countdown ended, or shutdown fell back to restart
  shownChoice=s.choice;SetThreadExecutionState(ES_CONTINUOUS); // leaving now: stop keeping the display on
  for(int i=1;i<5;i++){EnableWindow(buttons[i],FALSE);InvalidateRect(buttons[i],0,FALSE);}
  InvalidateRect(window,0,FALSE);
 }
 auto set=[](int i,const S& t){wchar_t b[128];GetWindowTextW(buttons[i],b,128);if(t!=b){SetWindowTextW(buttons[i],t.c_str());InvalidateRect(buttons[i],0,FALSE);}};
 set(0,expanded?L"收合技術日誌 ▲":L"展開技術日誌 ▼");
 set(1,okbprog::rebootLabel(s.choice,s.end!=End::Destroyed,s.paused,s.remaining));
 set(2,s.paused?L"繼續倒數":L"暫停倒數");set(3,okbprog::shutdownLabel(s.choice));set(4,L"開啟命令提示字元（進階救援）");
}
static void refreshLog(){
 S add;bool reset=false;
 {Lock l(guard);reset=state.logReset;add=reset?state.log:state.pendingLog;state.pendingLog.clear();state.logReset=false;}
 if(add.empty()&&!reset)return;
 SCROLLINFO i{};i.cbSize=sizeof(i);i.fMask=SIF_ALL;bool bottom=!GetScrollInfo(edit,SB_VERT,&i)||i.nMax<=0||i.nPos+(int)i.nPage>=i.nMax;
 if(reset){SetWindowTextW(edit,add.c_str());bottom=true;}
 else{
  int n=GetWindowTextLengthW(edit);DWORD a=0,b=0;SendMessageW(edit,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);int first=(int)SendMessageW(edit,EM_GETFIRSTVISIBLELINE,0,0);
  if(!bottom)SendMessageW(edit,WM_SETREDRAW,FALSE,0);
  SendMessageW(edit,EM_SETSEL,n,n);SendMessageW(edit,EM_REPLACESEL,FALSE,(LPARAM)add.c_str());
  if(!bottom){SendMessageW(edit,EM_SETSEL,a,b);int now=(int)SendMessageW(edit,EM_GETFIRSTVISIBLELINE,0,0);SendMessageW(edit,EM_LINESCROLL,0,first-now);SendMessageW(edit,WM_SETREDRAW,TRUE,0);InvalidateRect(edit,0,TRUE);}
 }
 if(bottom)SendMessageW(edit,WM_VSCROLL,SB_BOTTOM,0);
}
static void expand(bool open){
 if(open==expanded)return;
 expanded=open;RECT r;GetWindowRect(window,&r);int screen=GetSystemMetrics(SM_CYSCREEN),from=r.bottom-r.top,to=open?std::min(px(740),screen):normalHeight;
 for(int i=1;i<=6&&from!=to;i++){int h=from+(to-from)*i/6,y=std::max(0,(screen-h)/2);SetWindowPos(window,0,r.left,y,r.right-r.left,h,SWP_NOZORDER|SWP_NOACTIVATE);UpdateWindow(window);Sleep(12);}
 place();labels();InvalidateRect(window,0,FALSE);SendMessageW(edit,WM_VSCROLL,SB_BOTTOM,0);
}
static void choose(Choice c){
 if(busy)return;
 {Lock l(guard);if(state.choice!=Choice::None)return;state.choice=c;} // first decision wins
 labels();SetEvent(choiceEvent);
}
static void rescuePrompt(){
 wchar_t p[MAX_PATH];GetSystemDirectoryW(p,MAX_PATH);S exe=S(p)+L"\\cmd.exe",cmd=L"\""+exe+L"\" /k";
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(CreateProcessW(exe.c_str(),&cmd[0],0,0,FALSE,CREATE_NEW_CONSOLE,0,0,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
}
static void blockShutdown(HWND h,bool on){
 HMODULE u=GetModuleHandleW(L"user32.dll");
 if(on){auto f=(BOOL(WINAPI*)(HWND,LPCWSTR))GetProcAddress(u,"ShutdownBlockReasonCreate");if(f)f(h,L"正在進行系統備份或還原，請勿關閉電源");}
 else{auto f=(BOOL(WINAPI*)(HWND))GetProcAddress(u,"ShutdownBlockReasonDestroy");if(f)f(h);}
}
static void drawButton(const DRAWITEMSTRUCT* i){
 HDC m=CreateCompatibleDC(i->hDC);RECT r=i->rcItem;HBITMAP b=CreateCompatibleBitmap(i->hDC,r.right,r.bottom);HGDIOBJ old=SelectObject(m,b);HGDIOBJ f=SelectObject(m,fontText);
 bool main=i->CtlID==ID_REBOOT,off=i->itemState&ODS_DISABLED,down=i->itemState&ODS_SELECTED;
 COLORREF back=main?(down?NAVY:ACCENT):(down?TRACK:WHITE),line=main?back:RGB(0xA9,0xB8,0xB6),ink=main?WHITE:INK;
 bool chosen=(main&&shownChoice==Choice::Reboot)||(i->CtlID==ID_SHUTDOWN&&shownChoice==Choice::Shutdown);
 if(off&&!chosen){ink=RGB(0x8A,0x97,0x9C);if(main)back=line=TRACK;}
 fill(m,r,PAPER);rounded(m,r,px(8),back,line);wchar_t t[128];GetWindowTextW(i->hwndItem,t,128);words(m,t,r,fontText,ink,DT_CENTER);
 if((i->itemState&ODS_FOCUS)&&!(i->itemState&ODS_NOFOCUSRECT)){RECT q=r;InflateRect(&q,-px(4),-px(4));SetTextColor(m,ink);DrawFocusRect(m,&q);}
 BitBlt(i->hDC,0,0,r.right,r.bottom,m,0,0,SRCCOPY);SelectObject(m,f);SelectObject(m,old);DeleteObject(b);DeleteDC(m);
}
static LRESULT CALLBACK procedure(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT p;HDC d=BeginPaint(h,&p);RECT r;GetClientRect(h,&r);HDC c=CreateCompatibleDC(d);HBITMAP b=CreateCompatibleBitmap(d,r.right,r.bottom);HGDIOBJ o=SelectObject(c,b),f=SelectObject(c,fontText);
  paint(c,r.right,r.bottom);BitBlt(d,p.rcPaint.left,p.rcPaint.top,p.rcPaint.right-p.rcPaint.left,p.rcPaint.bottom-p.rcPaint.top,c,p.rcPaint.left,p.rcPaint.top,SRCCOPY);
  SelectObject(c,f);SelectObject(c,o);DeleteObject(b);DeleteDC(c);EndPaint(h,&p);return 0;}
 case WM_TIMER:{
  RECT r;GetClientRect(h,&r);double W=r.right/zoom;
  if(w==1){ // animation only: never touches the measured percentage
   frame++;double p;{Lock g(guard);p=state.percent;}
   if(p<shownBar)shownBar=std::max(0.0,p);else shownBar+=(p-shownBar)*0.3;
   if(busy){RECT q=box(30,176,W-174,206);InvalidateRect(h,&q,FALSE);q=box(30,218,58,242);InvalidateRect(h,&q,FALSE);}
  }else if(w==2){RECT q=box(16,106,W-16,316);InvalidateRect(h,&q,FALSE);labels();refreshLog();}
  else if(w==3){
   InvalidateRect(h,0,FALSE);
   static unsigned awake=0; // also restart the idle timers, in case the continuous request is not honoured
   if(shownChoice==Choice::None&&++awake%30==0)SetThreadExecutionState(ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED);
  }
  return 0;}
 case WM_SIZE:place();InvalidateRect(h,0,FALSE);return 0;
 case WM_DRAWITEM:drawButton((const DRAWITEMSTRUCT*)l);return TRUE;
 case WM_CTLCOLORSTATIC:SetTextColor((HDC)w,INK);SetBkColor((HDC)w,WHITE);return (LRESULT)GetStockObject(WHITE_BRUSH);
 case WM_COMMAND:
  if(LOWORD(w)>=ID_LOG&&LOWORD(w)<=ID_COMMAND&&!IsWindowVisible(GetDlgItem(h,LOWORD(w))))return 0; // not offered in this state
  switch(LOWORD(w)){
  case IDOK:{HWND f=GetFocus();for(HWND b:buttons)if(f==b)SendMessageW(b,BM_CLICK,0,0);break;}
  case ID_LOG:expand(!expanded);break;
  case ID_REBOOT:choose(Choice::Reboot);break;
  case ID_SHUTDOWN:choose(Choice::Shutdown);break;
  case ID_PAUSE:if(!busy){{Lock g(guard);state.paused=!state.paused;}labels();}break;
  case ID_COMMAND:if(!busy)rescuePrompt();break;
  }
  return 0;
 case WM_SYSCOMMAND:
  if(((w&0xFFF0)==SC_SCREENSAVE||(w&0xFFF0)==SC_MONITORPOWER)&&shownChoice==Choice::None)return 0; // keep the result visible
  if((w&0xFFF0)!=SC_CLOSE)break; // fall through: Alt+F4 arrives here
  [[fallthrough]];
 case WM_CLOSE:if(busy){noticeUntil=GetTickCount64()+4000;InvalidateRect(h,0,FALSE);}return 0; // finished: use the buttons
 case WM_QUERYENDSESSION:return busy?FALSE:TRUE;
 case WM_OKB_END:{
  End e;{Lock g(guard);e=state.end;}
  endShown=true;blockShutdown(h,false);SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED);
  if(e==End::Failure||e==End::Destroyed)expand(true);
  place();labels();SetFocus(buttons[0]);InvalidateRect(h,0,FALSE);return 0;}
 case WM_OKB_EXIT:DestroyWindow(h);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
static BOOL WINAPI consoleEvent(DWORD){return busy?TRUE:FALSE;}
static void prepareConsole(){
 HANDLE in=GetStdHandle(STD_INPUT_HANDLE);DWORD mode=0;
 if(GetConsoleMode(in,&mode)){mode&=~(DWORD)(ENABLE_QUICK_EDIT_MODE|ENABLE_INSERT_MODE);SetConsoleMode(in,mode|ENABLE_EXTENDED_FLAGS);}
 SetConsoleCtrlHandler(consoleEvent,TRUE);
}
static bool createWindow(){
 auto aware=(BOOL(WINAPI*)())GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDPIAware");if(aware)aware();
 int sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN);HDC d=GetDC(0);double dpi=d?GetDeviceCaps(d,LOGPIXELSY)/96.0:1;if(d)ReleaseDC(0,d);
 // WinPE stays at 96 DPI even on 4K panels, so also grow with screen height.
 zoom=std::max(std::max(1.0,dpi),sh/1080.0);zoom=std::min(zoom,std::min(sw/820.0,sh/580.0));
 loadFonts();
 WNDCLASSEXW c{};c.cbSize=sizeof(c);c.lpfnWndProc=procedure;c.hInstance=GetModuleHandleW(0);c.hCursor=LoadCursorW(0,(LPCWSTR)IDC_ARROW);c.hIcon=LoadIconW(0,(LPCWSTR)IDI_APPLICATION);c.lpszClassName=L"OKBTW.Offline";
 if(!RegisterClassExW(&c))return false;
 int w=std::min(px(820),sw),hgt=std::min(px(580),sh);normalHeight=hgt;
 HWND h=CreateWindowExW(0,c.lpszClassName,L"OneKeyBackup TW 一鍵備份還原",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,(sw-w)/2,(sh-hgt)/2,w,hgt,0,0,c.hInstance,0);
 if(!h)return false;
 const int ids[5]={ID_LOG,ID_REBOOT,ID_PAUSE,ID_SHUTDOWN,ID_COMMAND};bool ok=true;
 for(int i=0;i<5;i++){buttons[i]=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,1,1,h,(HMENU)(INT_PTR)ids[i],c.hInstance,0);ok=ok&&buttons[i];}
 edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_BORDER|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,0,0,1,1,h,(HMENU)(INT_PTR)ID_EDIT,c.hInstance,0);
 if(!ok||!edit){DestroyWindow(h);MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){}return false;}
 SendMessageW(edit,WM_SETFONT,(WPARAM)fontLog,0);SendMessageW(edit,EM_SETLIMITTEXT,LOG_LIMIT*2,0);
 EnableMenuItem(GetSystemMenu(h,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_GRAYED);
 window=h;return true;
}
struct Job{int (*work)();int result;};
static DWORD WINAPI worker(LPVOID p){
 Job* j=(Job*)p;
 try{j->result=j->work();}catch(...){j->result=1;}
 busy=false;PostMessageW(window,WM_OKB_EXIT,0,0);return 0;
}
// Shows the window and runs work on its own thread. If the window cannot be
// created, work runs here with the original console output.
static int run(int (*work)()){
 InitializeCriticalSection(&guard);InitializeCriticalSection(&fileGuard);
 prepareConsole();state.started=GetTickCount64();state.eta.reset(seconds());
 HWND console=GetConsoleWindow();
 choiceEvent=CreateEventW(0,FALSE,FALSE,0);stopEvent=CreateEventW(0,TRUE,FALSE,0);
 if(!choiceEvent||!stopEvent||!createWindow()){if(console)ShowWindow(console,SW_SHOW);return work();}
 uiActive=true;Job job{work,1};
 HANDLE sampler=CreateThread(0,0,monitor,0,0,0),thread=CreateThread(0,0,worker,&job,0,0);
 if(!thread){uiActive=false;SetEvent(stopEvent);DestroyWindow(window);window=0;if(console)ShowWindow(console,SW_SHOW);return work();}
 if(console)ShowWindow(console,SW_HIDE);
 blockShutdown(window,true);SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED);
 place();labels();ShowWindow(window,SW_SHOW);SetForegroundWindow(window);UpdateWindow(window);
 SetTimer(window,1,60,0);SetTimer(window,2,200,0);SetTimer(window,3,1000,0);
 MSG m;while(GetMessageW(&m,0,0,0)>0)if(!IsDialogMessageW(window,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
 // Only the worker ends the window. If the loop stopped for any other reason,
 // return to console output and never abandon a running disk operation.
 uiActive=false;
 if(WaitForSingleObject(thread,0)!=WAIT_OBJECT_0&&console&&busy)ShowWindow(console,SW_SHOW);
 WaitForSingleObject(thread,INFINITE);CloseHandle(thread);SetThreadExecutionState(ES_CONTINUOUS);
 SetEvent(stopEvent);if(sampler){WaitForSingleObject(sampler,5000);CloseHandle(sampler);}
 bool chosen;{Lock l(guard);chosen=state.choice!=Choice::None;}
 if(console&&!chosen)ShowWindow(console,SW_SHOW);
 return job.result;
}

// ---- plain-language explanation of internal error codes ------------------
static S explain(const std::string& code){
 struct Pair{const char* key;const wchar_t* text;};
 static const Pair table[]={
  {"MiniNT absent",L"這個程式只能在離線還原環境中執行。"},
  {"UpdateBootInfo",L"無法讀取這台電腦的開機資訊。"},
  {"exactly one matching store",L"找不到對應的 OneKeyBackup 資料夾，或找到不只一個。"},
  {"stale running task",L"上次的作業沒有正常結束，需先檢查後再重試。"},
  {"task id already completed",L"這項任務已經執行過，不會重複執行。"},
  {"task id",L"任務設定內容不正確。"},
  {"claim task",L"無法鎖定任務設定檔。"},
  {"system partition identity ambiguous",L"無法唯一確認系統磁碟，為了安全已停止。"},
  {"NTFS required",L"系統磁碟與資料磁碟都必須是 NTFS 格式。"},
  {"Windows hive missing",L"在系統磁碟上找不到 Windows。"},
  {"insufficient space",L"資料磁碟可用空間不足，尚未開始備份。"},
  {"estimate",L"備份大小估算值不正確。"},
  {"stale pending WIM",L"發現上次未完成的備份暫存檔，需先檢查後再重試。"},
  {"WIM staging copy failed",L"複製既有備份檔失敗，可能是空間不足或磁碟讀寫錯誤。"},
  {"fault injection",L"測試用的空間不足情境無法建立。"},{"fault-fill",L"測試用的空間不足情境無法建立。"},
  {"DISM failed",L"映像工具（DISM）回報錯誤，詳細內容請看技術日誌。"},
  {"wimlib-imagex",L"映像工具（wimlib）回報錯誤，詳細內容請看技術日誌。"},
  {"unexpected image count",L"備份檔內的時間點數量不符，已放棄這次備份。"},
  {"data total below",L"資料磁碟容量低於安全標準。"},
  {"atomic WIM commit",L"新備份無法完成最後寫入。"},
  {"restore index",L"指定的備份時間點不存在。"},
  {"restore WIM hash mismatch",L"備份檔的 SHA-256 不相符，檔案可能已損壞或被更動。"},
  {"restore confirmation identity mismatch",L"還原目標與當初確認的系統磁碟不一致。"},
  {"identity changed before format",L"系統磁碟識別資訊改變，已在格式化前停止。"},
  {"format failed",L"格式化系統磁碟失敗。"},
  {"changed after format",L"格式化後的磁碟識別資訊不一致。"},
  {"format did not clear",L"格式化後仍偵測到舊的系統檔案。"},
  {"restored loader missing",L"還原後找不到 Windows 開機檔案。"},
  {"Windows default",L"無法確認原本的 Windows 預設開機項。"},{"boot",L"處理開機檔案時發生錯誤。"},{"BCD",L"處理 Windows 開機設定時發生錯誤。"},
  {"WIM",L"備份映像檔無法開啟或內容不正確。"},{"wimgapi",L"離線環境缺少映像元件。"},
  {"sha",L"計算 SHA-256 時讀取檔案失敗。"},{"write",L"寫入紀錄檔失敗，可能是磁碟空間不足。"},
  {"CreateProcess",L"無法啟動離線環境中的系統工具。"},{"unsupported WinRE",L"不支援這個版本的離線環境。"},
  {"unknown task action",L"任務類型無法辨識。"}};
 for(auto& p:table)if(code.find(p.key)!=std::string::npos)return p.text;
 return L"發生未預期的錯誤，詳細內容請看技術日誌。";
}
}
#endif
