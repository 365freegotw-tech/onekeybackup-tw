// OneKeyBackup TW — keelungIT — MIT
// g++ -std=c++17 -Wall -Wextra -Werror tests/offline-progress-test.cpp -o /tmp/okb-progress-test && /tmp/okb-progress-test
#include "../common/offline-progress.h"
#include <cstdio>
using namespace okbprog;
static int passed=0,failed=0;
static void check(bool ok,const char* name){printf("%s  %s\n",ok?"PASS":"FAIL",name);(ok?passed:failed)++;}
static bool is(const wchar_t* s,double want){double v=-1;return parsePercent(s,v)&&std::fabs(v-want)<1e-6;}
static bool none(const wchar_t* s){double v=-1;return !parsePercent(s,v);}
struct Run{
 std::vector<double> pct;std::vector<Text> lines;Terminal t;
 Run(int c,int r,bool lf):t(c,r,lf){t.onLine=[this](const Text& s){lines.push_back(s);};t.onPercent=[this](double p){if(pct.empty()||pct.back()!=p)pct.push_back(p);};}
 void chunk(const wchar_t* s){t.feed(s);t.settle();}
};
int main(){
 // DISM
 check(is(L"[=== 0.1% ]",0.1),"DISM 0.1%");
 check(is(L"[=== 47.8% ]",47.8),"DISM 47.8%");
 check(is(L"[==== 12.3% ]",12.3),"DISM 12.3%");
 check(is(L"[==========================100.0%==========================]",100),"DISM 100.0% inside full bar");
 check(is(L"[                           0.0%                           ]",0),"DISM 0.0%");
 check(is(L"[===   47.8%",47.8),"DISM unfinished bar");
 check(is(L"12.3%",12.3)&&is(L"100.0%",100)&&is(L" 45% ",45),"bare percentages");
 check(none(L"[=== 100.1% ]")&&none(L"[=== 999% ]")&&none(L"-5%")&&none(L"1000%"),"out of range rejected");
 check(none(L"Version: 10.0.26100.1")&&none(L"Image Version: 10.0.19045.3803"),"version numbers rejected");
 check(none(L"Deployment Image Servicing and Management tool")&&none(L"Saving image")&&none(L"Applying image")&&none(L"The operation completed successfully.")&&none(L""),"scan and status text rejected");
 check(none(L"Capturing E:\\50% off\\file.txt")&&none(L"Error: 0x80070070 disk 98% full")&&none(L"10.0.26100.1%")&&none(L"[12:30] 45% abc]"),"stray percent signs rejected");
 // wimlib
 check(is(L"(12% done)",12)&&is(L"100% done",100)&&is(L"Archiving file data: 1 GiB of 2 GiB (45% done)",45),"wimlib (N% done)");
 check(is(L"Archiving file data: 512 MiB of 4096 MiB (12%) done",12)&&is(L"Extracting file data: 9 GiB of 9 GiB (100%) done",100),"wimlib actual format (N%) done");
 check(is(L"Verifying integrity of \"D:\\50% done\\images.wim\": 3 MiB of 10 MiB (30%) done",30),"wimlib uses last value, not path");
 check(none(L"12345 MiB scanned (6789 files, 1011 directories)")&&none(L"Using XPRESS compression with 4 threads"),"wimlib scan rejected");

 // Pipe, CR separated, split at arbitrary points, no LF
 {Run r(4096,2,true);r.chunk(L"\r\nDeployment Image Servicing and Management tool\r\nVersion: 10.0.26100.1\r\n\r\nSaving image\r\n");
  check(r.pct.empty()&&r.lines.size()==3&&r.lines[1]==L"Version: 10.0.26100.1","pipe: header lines, no progress");
  r.chunk(L"\r[=    3.4");check(r.pct.empty(),"pipe: half a number is not progress");
  r.chunk(L"% ]");check(r.pct.size()==1&&std::fabs(r.pct[0]-3.4)<1e-6,"pipe: reported immediately without CR or LF");
  r.chunk(L"\r[==   9.9% ]\r[===  10.0% ]");r.chunk(L"\r\nThe operation completed successfully.\r\n");r.t.finish();
  check(r.pct.back()==10.0&&r.lines.back()==L"The operation completed successfully."&&r.lines.size()==5,"pipe: progress collapses to one log line");}
 // ConPTY: escapes, full repaint, and changed-cells-only repaint
 {Run r(120,30,false);r.chunk(L"\x1b[?25l\x1b[2J\x1b[m\x1b[H\x1b]0;X:\\windows\\system32\\dism.exe\x07\x1b[?25h");
  r.chunk(L"\r\nDeployment Image Servicing and Management tool\r\nVersion: 10.0.26100.1\r\n\r\n\x1b[32mSaving image\x1b[m\r\n");
  check(r.pct.empty()&&r.lines.size()==3&&r.lines[2]==L"Saving image","ConPTY: escapes and window title removed");
  r.chunk(L"\r[=\x1b[26X\x1b[26C0.1%\x1b[27X\x1b[27C]");check(r.pct.size()==1&&std::fabs(r.pct[0]-0.1)<1e-6,"ConPTY: spaces drawn as ECH+CUF");
  r.chunk(L"\x1b[6;29H5");check(std::fabs(r.pct.back()-5.1)<1e-6,"ConPTY: only the changed cell repainted");
  r.chunk(L"\x1b[6;28H47.8%\r\n");check(std::fabs(r.pct.back()-47.8)<1e-6,"ConPTY: absolute cursor position");}
 {Run r(120,30,false);r.chunk(L"\x1b[");r.chunk(L"3");r.chunk(L"2m12");r.chunk(L".5%");check(r.pct.size()==1&&r.pct[0]==12.5,"ConPTY: escape split across reads");}
 {Run r(20,3,false);r.chunk(L"a\r\nb\r\nc\r\nd\r\n");r.t.finish();check(r.lines.size()==4&&r.lines[3]==L"d","ConPTY: scrolling keeps every line once");}
 {Run r(120,30,false);r.chunk(L"\x5099\x4efd OK\r\n");check(r.lines.size()==1&&r.lines[0]==L"\x5099\x4efd OK","ConPTY: wide characters");}

 // ETA
 {Eta e;double s=-1;e.reset(100);check(!e.get(101,s),"ETA: none without progress");
  e.update(101,0.2);e.update(102,0.6);e.update(103,0.9);check(!e.get(110,s),"ETA: none below 1%");
  e.reset(100);e.update(100,1);e.update(101,2);check(!e.get(106,s),"ETA: none with one advance");
  e.update(102,3);check(!e.get(104,s),"ETA: none before 5 seconds");check(e.get(105.5,s),"ETA: available after all conditions");}
 {Eta e;double s=0,prev=1e9;bool down=true,close=true;e.reset(0);
  for(int t=0;t<100;t++){e.update(t,t);if(t>=6){if(!e.get(t,s)||s>=prev)down=false;if(std::fabs(s-(100-t))>1.5)close=false;prev=s;}}
  check(down,"ETA: steady progress decreases");check(close,"ETA: steady progress is accurate");}
 {Eta e;double s=0;e.reset(0);for(int t=0;t<=10;t++)e.update(t,t);double a=0;e.get(10,a);
  bool sane=true;for(double t=10;t<4000;t+=.5){e.update(t,10);if(e.get(t,s)&&(!(s>=0)||!std::isfinite(s)||s<a-1e-6))sane=false;}
  check(sane,"ETA: stall never negative, NaN or shrinking");check(!e.get(60,s),"ETA: withdrawn after a long stall");
  e.update(4001,11);check(!e.get(4001,s)||(s>=0&&std::isfinite(s)),"ETA: sane after resuming");}
 {Eta e;double s=0;e.reset(0);for(int t=0;t<=60;t++)e.update(t,t);check(e.get(60,s),"ETA: available mid stage");
  e.reset(60);check(!e.get(61,s),"ETA: cleared on new stage");e.update(61,50);e.update(62,51);e.update(63,2);check(!e.get(70,s),"ETA: cleared when percentage restarts");}
 {Eta e;double s=0;e.reset(0);for(int t=0;t<=100;t+=10)e.update(t,t);check(!e.get(100,s),"ETA: none at 100%");
  e.reset(0);e.update(1,5);e.update(1,6);e.update(1,7);check(!e.get(6,s),"ETA: zero interval does not divide");}
 // Formatting
 check(formatPercent(34.5)==L"34.5%"&&formatPercent(99.99)==L"99.9%"&&formatPercent(100)==L"100.0%"&&formatPercent(0.1)==L"0.1%","format: percentage never rounds up to 100");
 check(formatClock(258)==L"00:04:18"&&formatEta(450)==L"約 7 分 30 秒"&&formatEta(3)==L"不到 10 秒"&&formatEta(3900)==L"約 1 小時 5 分"&&formatEta(120)==L"約 2 分鐘","format: times");
 check(formatBytes(142.5*1048576)==L"142.5 MB"&&formatBytes(0)==L"0 B","format: sizes");

 // Power state wording
 {Text r=L"正在重新開機";bool never=true;
  for(bool automatic:{true,false})for(bool paused:{true,false})for(int left:{20,1,0,-1})
   for(const Text& t:{rebootLabel(Choice::Shutdown,automatic,paused,left),shutdownLabel(Choice::Shutdown),powerBanner(Choice::Shutdown)})if(t.find(r)!=Text::npos)never=false;
  check(never,"power: shutdown never says restarting");}
 check(rebootLabel(Choice::Shutdown,true,true,9)==L"立即重新開機"&&shutdownLabel(Choice::Shutdown)==L"正在安全關機…"&&powerBanner(Choice::Shutdown)==L"正在安全關機，請稍候…","power: shutdown wording");
 check(rebootLabel(Choice::Reboot,true,false,0)==L"正在重新開機…"&&rebootLabel(Choice::Reboot,false,false,0)==L"正在重新開機…"&&shutdownLabel(Choice::Reboot)==L"安全關機"&&powerBanner(Choice::Reboot)==L"正在重新開機，請稍候…","power: restart wording");
 check(rebootLabel(Choice::None,true,false,18)==L"立即重新開機（18 秒後自動重開）"&&rebootLabel(Choice::None,true,false,-1)==L"立即重新開機（0 秒後自動重開）"&&rebootLabel(Choice::None,true,true,18)==L"立即重新開機（倒數已暫停）"&&rebootLabel(Choice::None,false,false,0)==L"重新開機"&&shutdownLabel(Choice::None)==L"安全關機"&&powerBanner(Choice::None).empty(),"power: nothing chosen yet");
 // Activity wording follows the work really being done
 check(workOf(L"/Capture-Image /Compress:fast /ImageFile:\"D:\\a.wim\" /CaptureDir:\"C:\\\\\"")==Work::Capture&&workOf(L"/Append-Image /ImageFile:\"D:\\a.wim\" /CaptureDir:\"C:\\\\\"")==Work::Capture&&workOf(L"capture \"C:\\\\\" x")==Work::Capture&&workOf(L"append \"C:\\\\\" x")==Work::Capture,"activity: backup commands");
 check(workOf(L"/Apply-Image /ImageFile:\"D:\\a.wim\" /Index:1 /ApplyDir:\"C:\\\\\"")==Work::Apply&&workOf(L"apply \"D:\\a.wim\" 1 \"C:\\\\\" --check")==Work::Apply,"activity: restore commands");
 check(workOf(L"/s \"D:\\format.txt\"")==Work::Other&&workOf(L"/Get-WimInfo /WimFile:\"D:\\a.wim\"")==Work::Other&&workOf(L"verify \"D:\\a.wim\"")==Work::Other&&workOf(L"")==Work::Other,"activity: other commands");
 check(activityText(Work::Capture)==L"正在分析／壓縮系統檔案…"&&activityText(Work::Apply)==L"正在解析／寫入系統檔案…"&&activityText(Work::Other)==L"正在處理磁碟與系統設定…","activity: wording");
 check(captureLine(true,L"ignored")==L"CAPTURE mode=conpty"&&captureLine(false,L"conpty-unavailable")==L"CAPTURE mode=pipe (reason=conpty-unavailable)","capture: diagnostic line");
 printf("TOTAL %d passed, %d failed\n",passed,failed);return failed!=0;
}
