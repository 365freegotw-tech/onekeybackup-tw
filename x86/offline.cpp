// OneKeyBackup TW PoC — keelungIT — MIT
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <objbase.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstdio>
#include <cwctype>
#include "../common/offline-ui.h"
using S=std::wstring;
using U=unsigned long long;
static S root, logpath, id=L"unclaimed";
static bool destructive=false;
static std::string utf8(const S& s) { int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),0,0,0,0); std::string o(n,0); WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),o.data(),n,0,0); return o; }
static S num(U n){return std::to_wstring(n);}
static S stamp(){ SYSTEMTIME t; FILETIME f; GetSystemTimeAsFileTime(&f); ULARGE_INTEGER q; q.LowPart=f.dwLowDateTime;q.HighPart=f.dwHighDateTime;q.QuadPart+=8ULL*3600*10000000; f.dwLowDateTime=q.LowPart;f.dwHighDateTime=q.HighPart;FileTimeToSystemTime(&f,&t);wchar_t b[80];swprintf(b,80,L"%04u-%02u-%02u %02u:%02u:%02u +08:00",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);return b; }
static void write(const S& p,const std::string& s,bool append=false){ HANDLE h=CreateFileW(p.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,0,append?OPEN_ALWAYS:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h==INVALID_HANDLE_VALUE) throw std::runtime_error("write failed");DWORD n;BOOL ok=WriteFile(h,s.data(),(DWORD)s.size(),&n,0);FlushFileBuffers(h);CloseHandle(h);if(!ok||n!=s.size())throw std::runtime_error("short write"); }
static void log(const S& s){ S line=stamp()+L" "+s+L"\r\n";std::string a=utf8(line);okbui::text(line);fwrite(a.data(),1,a.size(),stdout);fflush(stdout);if(!logpath.empty())write(logpath,a,true); }
static void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
static bool exists(const S& p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
static S ini(const S& p,const wchar_t* k){wchar_t b[1024];GetPrivateProfileStringW(L"OKB",k,L"",b,1024,p.c_str());return b;}
static bool equal(const S&a,const S&b){return _wcsicmp(a.c_str(),b.c_str())==0;}
static S quote(const S& a){require(a.find(L'"')==S::npos,"invalid quote");size_t trailing=0;while(trailing<a.size()&&a[a.size()-1-trailing]==L'\\')trailing++;return L"\""+a+S(trailing,L'\\')+L"\"";}
static S partitionPath(const S& p){
 HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
 if(h==INVALID_HANDLE_VALUE)return L"";
 PARTITION_INFORMATION_EX v{};STORAGE_DEVICE_NUMBER dev{};DWORD n=0;
 bool ok=DeviceIoControl(h,IOCTL_DISK_GET_PARTITION_INFO_EX,0,0,&v,sizeof(v),&n,0)
      &&DeviceIoControl(h,IOCTL_STORAGE_GET_DEVICE_NUMBER,0,0,&dev,sizeof(dev),&n,0);
 CloseHandle(h);if(!ok||v.PartitionStyle!=PARTITION_STYLE_MBR)return L"";
 S disk=L"\\\\.\\PhysicalDrive"+num(dev.DeviceNumber);
 h=CreateFileW(disk.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
 if(h==INVALID_HANDLE_VALUE)return L"";
 std::vector<BYTE> layoutBytes(4096);
 ok=DeviceIoControl(h,IOCTL_DISK_GET_DRIVE_LAYOUT_EX,0,0,layoutBytes.data(),(DWORD)layoutBytes.size(),&n,0);
 CloseHandle(h);if(!ok)return L"";
 auto layout=reinterpret_cast<DRIVE_LAYOUT_INFORMATION_EX*>(layoutBytes.data());
 if(layout->PartitionStyle!=PARTITION_STYLE_MBR)return L"";
 wchar_t b[80];swprintf(b,80,L"%08X:%016llX",layout->Mbr.Signature,(unsigned long long)v.StartingOffset.QuadPart);
 return b;
}
static S partition(wchar_t d){return partitionPath(S(L"\\\\.\\")+d+L":");}
static S fs(wchar_t d){wchar_t p[]={d,L':',L'\\',0},b[40];if(!GetVolumeInformationW(p,0,0,0,0,0,b,40))return L"";return b;}
static U size(const S& p){WIN32_FILE_ATTRIBUTE_DATA a;require(GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a),"file size unavailable");return ((U)a.nFileSizeHigh<<32)|a.nFileSizeLow;}
static U freebytes(wchar_t d,U* total=nullptr){wchar_t p[]={d,L':',L'\\',0};ULARGE_INTEGER f,t;require(GetDiskFreeSpaceExW(p,&f,&t,0),"disk capacity unavailable");if(total)*total=t.QuadPart;return f.QuadPart;}
static S hash(const S& path){ BCRYPT_ALG_HANDLE a=0;BCRYPT_HASH_HANDLE h=0;require(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0)==0,"sha algorithm");require(BCryptCreateHash(a,&h,0,0,0,0,0)==0,"sha create");HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0);require(f!=INVALID_HANDLE_VALUE,"sha input");okbui::Operation op(L"正在計算 SHA-256："+okbui::leaf(path));LARGE_INTEGER total{};GetFileSizeEx(f,&total);U done=0,shown=0;std::vector<BYTE>b(1<<20);DWORD n;BOOL ok;while((ok=ReadFile(f,b.data(),(DWORD)b.size(),&n,0))&&n){require(BCryptHashData(h,b.data(),n,0)==0,"sha update");done+=n;if(done-shown>=(8U<<20)||done==(U)total.QuadPart){shown=done;okbui::bytes(done,(U)total.QuadPart);}}CloseHandle(f);require(ok,"sha read");BYTE v[32];require(BCryptFinishHash(h,v,32,0)==0,"sha finish");BCryptDestroyHash(h);BCryptCloseAlgorithmProvider(a,0);S o;for(BYTE c:v){wchar_t x[3];swprintf(x,3,L"%02x",c);o+=x;}return o;}
// Tool output goes to the window and, best effort, to the same job log.
static void childLine(const S& s){S line=stamp()+L" | "+s+L"\r\n";okbui::text(line);if(!logpath.empty())try{write(logpath,utf8(line),true);}catch(const std::exception&){}}
static DWORD run(const S& exe,const S& args){ S cmd=quote(exe)+L" "+args;log(L"RUN "+cmd);DWORD rc=1;
 if(okbui::active()){S name=okbui::leaf(exe);bool imaging=equal(name,L"dism.exe")||equal(name,L"wimlib-imagex.exe");
  okbui::Operation op(L"正在執行 "+name,imaging?okbprog::workOf(args):okbui::Work::Other);
  require(okbui::runCaptured(exe,cmd,okbui::percent,childLine,rc,imaging),"CreateProcess failed");
 }else{STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};require(CreateProcessW(exe.c_str(),cmd.data(),0,0,TRUE,0,0,0,&si,&pi),"CreateProcess failed");CloseHandle(pi.hThread);WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&rc);CloseHandle(pi.hProcess);}
 log(L"EXIT "+num(rc));return rc;}
static S sys(const wchar_t* exe){wchar_t p[MAX_PATH];GetSystemDirectoryW(p,MAX_PATH);return S(p)+L"\\"+exe;}
static void dism(const S& args){DWORD rc=run(sys(L"dism.exe"),args+L" /English /LogPath:"+quote(root+L"\\logs\\"+id+L"-dism.log")+L" /ScratchDir:"+quote(root+L"\\scratch"));require(rc==0,"DISM failed; see dism log and exit code");}
static bool win7(){using Version=LONG(WINAPI*)(PRTL_OSVERSIONINFOW);HMODULE n=GetModuleHandleW(L"ntdll.dll");auto version=(Version)GetProcAddress(n,"RtlGetVersion");require(version!=0,"OS version unavailable");RTL_OSVERSIONINFOW v{};v.dwOSVersionInfoSize=sizeof(v);require(version(&v)==0,"OS version query failed");log(L"WinRE version="+num(v.dwMajorVersion)+L"."+num(v.dwMinorVersion));require((v.dwMajorVersion==6&&v.dwMinorVersion==1)||v.dwMajorVersion>=10,"unsupported WinRE version");return v.dwMajorVersion==6;}
static void wimlib(const S& args){S exe=sys(L"..\\..\\OKB\\wimlib-imagex.exe");require(exists(exe),"Win7 wimlib-imagex missing");require(run(exe,args)==0,"wimlib-imagex failed");}
static void wimInfo(const S& image,const S& index,bool old){if(old)wimlib(L"info "+quote(image)+L" "+index);else dism(L"/Get-WimInfo /WimFile:"+quote(image)+L" /Index:"+index);}
static unsigned images(const S& p){using Create=HANDLE(WINAPI*)(PCWSTR,DWORD,DWORD,DWORD,DWORD,PDWORD);using Count=DWORD(WINAPI*)(HANDLE);using Close=BOOL(WINAPI*)(HANDLE);HMODULE m=LoadLibraryW(L"wimgapi.dll");require(m!=0,"wimgapi missing");auto c=(Create)GetProcAddress(m,"WIMCreateFile");auto n=(Count)GetProcAddress(m,"WIMGetImageCount");auto close=(Close)GetProcAddress(m,"WIMCloseHandle");require(c&&n&&close,"wimgapi exports missing");DWORD disposition;HANDLE h=c(p.c_str(),0x80000000,3,0,0,&disposition);require(h&&h!=INVALID_HANDLE_VALUE,"WIM open failed");unsigned count=n(h);close(h);FreeLibrary(m);require(count>0,"WIM has no images");return count;}
static void result(bool ok,const char* message){S p=root+L"\\results\\"+id+L".json";std::string s="{\"task_id\":\""+utf8(id)+"\",\"status\":\""+(ok?"PASS":"FAIL")+"\",\"message\":\""+message+"\",\"time_taipei\":\""+utf8(stamp())+"\",\"destructive_started\":"+(destructive?"true":"false")+"}\r\n";write(p+L".tmp",s);require(MoveFileExW((p+L".tmp").c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"result commit");}
static void inventory(){log(L"ARCH x86; offline OS="+S(_wgetenv(L"SystemRoot")?_wgetenv(L"SystemRoot"):L"unknown"));for(auto n:{L"dism.exe",L"bcdedit.exe",L"bcdboot.exe",L"diskpart.exe",L"wpeutil.exe",L"cmd.exe",L"cscript.exe",L"certutil.exe",L"manage-bde.exe",L"wimgapi.dll",L"mscoree.dll"})log(S(L"TOOL ")+n+(exists(sys(n))?L" PRESENT":L" ABSENT"));log(L"POWERSHELL "+num(exists(sys(L"WindowsPowerShell\\v1.0\\powershell.exe"))));for(wchar_t d=L'C';d<=L'Z';d++){S g=partition(d);if(!g.empty())log(S(L"VOLUME ")+d+L": MBR="+g+L" FS="+fs(d));}}
static S okbBootIdentity(const S& p){return partitionPath(p);}
#include "../common/offline-boot.h"
#include "../common/offline-flow.h"
static int offlineMain();
int wmain(int argc,wchar_t**argv){SetConsoleOutputCP(CP_UTF8);if(argc==3&&S(argv[1])==L"--sha256"){try{log(hash(argv[2]));return 0;}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}}
 return okbui::run(offlineMain);}
static int offlineMain(){bool formatted=false;S done=L"檢查完成";std::vector<S> facts;
try{
 okbui::stage(1,L"檢查磁碟與離線環境");
 HKEY k;require(RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\MiniNT",0,KEY_READ,&k)==ERROR_SUCCESS,"offline-only: MiniNT absent");RegCloseKey(k);
 int found=0;for(wchar_t d=L'C';d<=L'Z';d++){if(d==L'X')continue;S p=S(1,d)+L":\\OneKeyBackup";if(exists(p+L"\\store.marker")&&equal(ini(p+L"\\config.ini",L"DataPartition"),partition(d))){root=p;found++;}}
 require(found==1,"exactly one matching store required");CreateDirectoryW((root+L"\\logs").c_str(),0);CreateDirectoryW((root+L"\\results").c_str(),0);CreateDirectoryW((root+L"\\scratch").c_str(),0);logpath=root+L"\\logs\\boot.log";
 inventory();bool oldWinRE=win7();S task=root+L"\\task.ini",running=root+L"\\task.running.ini";
 require(!exists(running),"stale running task; inspect before retry");
 if(!exists(task)){log(L"No task. Returning to Windows without changing disks.");okbui::disks(L"不適用（沒有任務）",root);okbui::fileText(L"不適用");okbui::check(okbui::Check::Waiting,L"不適用");leave(okbui::End::NoTask,L"目前沒有待執行的備份或還原任務",{L"將在 10 秒後安全返回 Windows。",L"若想先查看這個畫面，請按「暫停倒數」。"},10);return 0;}
 id=ini(task,L"Id");require(!id.empty()&&id.size()<70,"task id");for(wchar_t c:id)require((c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9')||c==L'_'||c==L'-',"task id chars");logpath=root+L"\\logs\\"+id+L".log";
 require(!exists(root+L"\\results\\"+id+L".json"),"task id already completed");require(MoveFileExW(task.c_str(),running.c_str(),MOVEFILE_WRITE_THROUGH),"claim task");
 S action=ini(running,L"Action");okbui::setAction(action==L"backup"?okbui::Action::Backup:action==L"restore"?okbui::Action::Restore:okbui::Action::Inventory);S cfg=root+L"\\config.ini";S sg=ini(cfg,L"SystemPartition");wchar_t source=0;int matches=0;for(wchar_t d=L'C';d<=L'Z';d++)if(!sg.empty()&&equal(partition(d),sg)){source=d;matches++;}
 require(matches==1&&source!=root[0]&&source!=L'X',"system partition identity ambiguous");require(equal(fs(source),L"NTFS")&&equal(fs(root[0]),L"NTFS"),"NTFS required");S src=S(1,source)+L":\\";
 require(exists(src+L"Windows\\System32\\config\\SYSTEM"),"Windows hive missing");log(L"IDENTITY system="+sg+L" source="+src+L" data="+partition(root[0]));
 S image=root+L"\\images.wim",stage=root+L"\\images.pending.wim";
 if(action==L"restore"){okbui::stage(1,L"檢查系統磁碟與備份檔案");okbui::disks(image+L"（時間點 #"+ini(running,L"Index")+L"）",describe(source,L"系統槽"));}
 else{okbui::disks(describe(source,L"系統槽"),root+L"（"+okbui::capacity(root,true)+L"）");okbui::watch(stage,image,root);}
 if(action==L"inventory") {okbui::stageText(L"檢查裝置資訊");log(L"Inventory only.");}
 else if(action==L"backup"){
  U total=0;U used=0;U sf=freebytes(source,&total);used=total-sf;U old=exists(image)?size(image):0;
  // E=online used bytes (coefficient 1.0), augmented by offline used bytes.
  S est=ini(running,L"EstimateBytes");require(!est.empty()&&est.find_first_not_of(L"0123456789")==S::npos,"invalid estimate");U estimate=std::stoull(est);U estimateFloor=old?(used*7+9)/10:used;if(estimate<estimateFloor)estimate=estimateFloor;require(estimate<1000000000000000ULL,"estimate range");U minimum=(estimate*11+9)/10;U need=old+minimum+512ULL*1024*1024;
  log(L"SPACE used="+num(used)+L" estimate="+num(estimate)+L" old_wim="+num(old)+L" required="+num(need)+L" free="+num(freebytes(root[0])));
  require(freebytes(root[0])>=need,"insufficient space before capture; original image untouched");require(!exists(stage),"stale pending WIM; inspect before retry");unsigned before=old?images(image):0;
  try {
   okbui::stage(2,old?L"複製既有備份檔以保護原檔":L"首次備份，沒有既有備份檔需要保護");
   if(old){log(L"SHA256 original="+hash(image));okbui::Operation op(L"正在複製既有備份檔，原檔不會被修改");require(CopyFileExW(image.c_str(),stage.c_str(),okbui::copyProgress,0,0,COPY_FILE_FAIL_IF_EXISTS),"WIM staging copy failed");}
   if(ini(running,L"TestFillAfterPreflight")==L"1") {
    require(old && exists(root+L"\\poc-disposable.marker"),"fault injection requires existing WIM and disposable VM marker");
    S fill=root+L"\\scratch\\fault-fill.bin";
    HANDLE f=CreateFileW(fill.c_str(),GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
    require(f!=INVALID_HANDLE_VALUE,"fault-fill create");
    U available=freebytes(root[0]);LARGE_INTEGER end;end.QuadPart=(LONGLONG)(available>64ULL*1024*1024?available-64ULL*1024*1024:0);
    BOOL ok=SetFilePointerEx(f,end,0,FILE_BEGIN)&&SetEndOfFile(f);CloseHandle(f);require(ok,"fault-fill allocate");
    log(L"FAULT-INJECTION after preflight: remaining="+num(freebytes(root[0]))+L"; append will encounter real disk exhaustion");
   }
   okbui::stage(3,oldWinRE?L"正在備份系統磁碟（wimlib 映像擷取）":L"正在備份系統磁碟（DISM 映像擷取）");
   if(oldWinRE){wimlib(S(old?L"append ":L"capture ")+quote(src)+L" "+quote(stage)+L" "+quote(id)+(old?L"":L" --compress=XPRESS")+L" --check --config="+quote(captureExclusions()));okbui::stage(4,L"驗證備份檔案完整性");okbui::check(okbui::Check::Busy,L"驗證中…");wimlib(L"verify "+quote(stage));}
   else {S args=old?L"/Append-Image":L"/Capture-Image /Compress:fast";dism(args+L" /ImageFile:"+quote(stage)+L" /CaptureDir:"+quote(src)+L" /Name:"+quote(id)+L" /CheckIntegrity /Verify /ConfigFile:"+quote(captureExclusions()));}
   okbui::stage(4,L"驗證備份檔案完整性");okbui::check(okbui::Check::Busy,L"驗證中…");
   require(images(stage)==before+1,"unexpected image count");wimInfo(stage,num(before+1),oldWinRE);
   U n=size(stage),dt;freebytes(root[0],&dt);require(dt>=(n*11+9)/10,"data total below 1.1 actual WIM size");log(L"SPACE actual_wim="+num(n)+L" data_total="+num(dt)+L" delta="+num(n-old)+L" index="+num(before+1));
   okbui::stage(5,L"計算 SHA-256 安全校驗碼");S sha=hash(stage);log(L"SHA256 pending="+sha);
   okbui::stage(6,L"安全寫入並完成確認");okbui::unwatch(); // no poll may hold the files during the commit
   DeleteFileW((root+L"\\scratch\\fault-fill.bin").c_str());
   require(MoveFileExW(stage.c_str(),image.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"atomic WIM commit failed");
   okbui::disks(describe(source,L"系統槽"),root+L"（"+okbui::capacity(root,true)+L"）"); // the replaced image has released its space
   okbui::fileText(okbprog::formatBytes((double)n));okbui::check(okbui::Check::Passed,S(L"已通過（")+S(oldWinRE?L"wimlib":L"DISM")+L" 完整性確認，SHA-256 校驗碼已產生）");
   done=L"系統備份已完成";facts={L"完整性驗證：通過（映像寫入驗證與結構檢查）",L"映像時間點數量："+num(before+1),L"SHA-256 前 16 碼："+sha.substr(0,16),L"最終備份檔大小："+okbprog::formatBytes((double)n)};
  }catch(...){okbui::unwatch();DeleteFileW((root+L"\\scratch\\fault-fill.bin").c_str());DeleteFileW(stage.c_str());if(old)log(L"SHA256 original-after-failure="+hash(image));throw;}
 }
 else if(action==L"restore"){
  S ix=ini(running,L"Index");require(!ix.empty()&&ix.find_first_not_of(L"0123456789")==S::npos,"invalid restore index");U index=std::stoull(ix);require(index>=1&&index<=images(image),"restore index missing");
  okbui::fileText(okbprog::formatBytes((double)size(image)));okbui::stage(2,L"驗證備份檔 SHA-256 與結構完整性");okbui::check(okbui::Check::Busy,L"驗證中…");
  S expected=ini(running,L"ImageSha256");require(expected.size()==64&&equal(hash(image),expected),"restore WIM hash mismatch");
  require(ini(running,L"ConfirmSystemPartition")==sg,"restore confirmation identity mismatch");
  wimInfo(image,ix,oldWinRE);
  okbui::check(okbui::Check::Passed,L"已通過（映像結構確認 + SHA-256 校驗相符）");okbui::stage(3,L"保護原開機設定（BCD 備份）");
  // Prepared before formatting: building the summary must never fail a finished restore.
  done=L"系統還原已完成";facts={L"完整性驗證：通過（SHA-256 相符，映像結構檢查完成）",L"已還原時間點：#"+ix+L"（備份檔共 "+num(images(image))+L" 個時間點）",L"SHA-256 前 16 碼："+expected.substr(0,16),L"備份檔大小："+okbprog::formatBytes((double)size(image))};
  prepareBootRestore();
  okbui::stage(4,L"安全格式化目標系統磁碟");
  require(equal(partition(source),sg),"identity changed before format");
  S dp=root+L"\\scratch\\format.txt";write(dp,"select volume "+std::string(1,(char)source)+"\r\nformat fs=ntfs quick label=Windows\r\nexit\r\n");
  log(L"DESTRUCTIVE format existing MBR partition only: "+sg);destructive=true;
  require(run(sys(L"diskpart.exe"),L"/s "+quote(dp))==0,"format failed");require(equal(partition(source),sg),"MBR identity changed after format");require(!exists(src+L"Windows\\System32\\config\\SYSTEM"),"format did not clear old system hive");
  formatted=true;okbui::stage(5,oldWinRE?L"正在還原系統磁碟（wimlib 映像寫入）":L"正在還原系統磁碟（DISM 映像寫入）");
  if(oldWinRE)wimlib(L"apply "+quote(image)+L" "+ix+L" "+quote(src)+L" --check");
  else dism(L"/Apply-Image /ImageFile:"+quote(image)+L" /Index:"+ix+L" /ApplyDir:"+quote(src)+L" /CheckIntegrity /Verify");
  okbui::stage(6,L"確認系統開機檔案並完成");
  require(exists(src+L"Windows\\System32\\winload.exe"),"restored loader missing");
  restoreBootFiles(src);
  log(L"MBR identity preserved "+partition(source)+L"; boot partition and original BCD retained.");
  okbui::disks(image+L"（時間點 #"+ix+L"｜"+okbui::capacity(root,true)+L"）",S(1,source)+L":\\（系統槽｜"+okbui::usage(src)+L"）");
 }
 else require(false,"unknown task action");
 result(true,"completed");MoveFileExW(running.c_str(),(root+L"\\results\\"+id+L".task.ini").c_str(),MOVEFILE_WRITE_THROUGH);okbui::unwatch();log(L"PASS; rebooting to Windows in 20 seconds");leaveSuccess(done,facts);return 0;
}catch(const std::exception&e){okbui::unwatch();S msg;for(const char*p=e.what();*p;p++)msg+=(wchar_t)(unsigned char)*p;try{log(L"FAIL "+msg);if(!root.empty()){result(false,e.what());if(id!=L"unclaimed")MoveFileExW((root+L"\\task.running.ini").c_str(),(root+L"\\results\\"+id+L".failed-task.ini").c_str(),MOVEFILE_WRITE_THROUGH);}}catch(...){}leaveFailure(e.what(),formatted);return destructive?2:1;}}
