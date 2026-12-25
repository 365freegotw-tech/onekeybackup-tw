// OneKeyBackup TW — keelungIT — MIT
// Pure progress logic (no Windows dependency): terminal reassembly, strict
// percentage parsing, ETA estimation and text formatting. Unit tested on the
// build host by tests/offline-progress-test.cpp.
#ifndef OKB_OFFLINE_PROGRESS_H
#define OKB_OFFLINE_PROGRESS_H
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <functional>
#include <string>
#include <vector>
namespace okbprog {
using Text=std::wstring;
using Big=unsigned long long;

inline bool digit(wchar_t c){return c>=L'0'&&c<=L'9';}
inline Text trim(const Text& s){
 size_t a=0,b=s.size();
 while(a<b&&(s[a]==L' '||s[a]==L'\t'))a++;
 while(b>a&&(s[b-1]==L' '||s[b-1]==L'\t'))b--;
 return s.substr(a,b-a);
}
// Reads "12", "12.3" or "100.0" ending just before position end (exclusive).
inline bool numberBefore(const Text& s,size_t end,size_t& begin,double& value){
 size_t p=end;int frac=0,whole=0;
 while(p>0&&digit(s[p-1])){p--;frac++;}
 if(!frac)return false;
 if(p>0&&s[p-1]==L'.'){
  p--;while(p>0&&digit(s[p-1])){p--;whole++;}
  if(!whole)return false;
 }else{whole=frac;frac=0;}
 if(whole>3||frac>4)return false;
 // Part of a version, path, negative number or word: not a progress value.
 if(p>0){wchar_t c=s[p-1];if(digit(c)||c==L'.'||c==L','||c==L'-'||c==L'\\'||c==L'/'||c==L':'||c==L'_'||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z'))return false;}
 double v=0,scale=1;bool dot=false;
 for(size_t i=p;i<end;i++){if(s[i]==L'.'){dot=true;continue;}if(dot){scale/=10;v+=(s[i]-L'0')*scale;}else v=v*10+(s[i]-L'0');}
 if(!(v>=0.0&&v<=100.0))return false;
 begin=p;value=v;return true;
}
// Accepts only known progress layouts. A stray "%" in a path or message, or a
// version number, is never reported as progress.
inline bool parsePercent(const Text& raw,double& value){
 Text s=trim(raw);size_t mark=s.find(L'%');
 if(mark==Text::npos)return false;
 size_t begin=0;double v=0;
 // 12.3%
 if(mark==s.size()-1&&numberBefore(s,mark,begin,v)&&begin==0){value=v;return true;}
 // DISM: [=====      12.3%            ]
 if(s[0]==L'['){
  if(!numberBefore(s,mark,begin,v))return false;
  for(size_t i=1;i<s.size();i++){
   if(i>=begin&&i<=mark)continue;
   if(s[i]==L']'&&i==s.size()-1)continue;
   if(s[i]!=L'='&&s[i]!=L' ')return false;
  }
  value=v;return true;
 }
 // wimlib: "... (45%) done", "(45% done)", "100% done". Use the last one.
 bool found=false;
 for(;mark!=Text::npos;mark=s.find(L'%',mark+1)){
  if(!numberBefore(s,mark,begin,v))continue;
  if(begin>0&&s[begin-1]!=L'('&&s[begin-1]!=L' ')continue;
  size_t next=mark+1;
  if(next<s.size()&&s[next]==L')')next++;
  if(next>=s.size()||s[next]!=L' ')continue;
  next++;
  bool word=false;
  for(const wchar_t* w:{L"done",L"written",L"verified"}){
   size_t n=std::wcslen(w);
   if(s.compare(next,n,w)==0&&(next+n==s.size()||!((s[next+n]>=L'a'&&s[next+n]<=L'z')||(s[next+n]>=L'A'&&s[next+n]<=L'Z'))))word=true;
  }
  if(word){value=v;found=true;}
 }
 return found;
}

// Minimal terminal. A pseudo console repaints cells instead of forwarding the
// child's bytes, so rows must be reassembled before they can be parsed.
// The same class handles plain pipe text (newlineReturns=true).
class Terminal {
public:
 std::function<void(const Text&)> onLine;
 std::function<void(double)> onPercent;
 Terminal(int columns,int rows,bool newlineReturns)
  :cols(columns),height(rows),lfReturns(newlineReturns),grid(rows),last(rows),dirty(rows,false){}
 void feed(const wchar_t* p,size_t n){for(size_t i=0;i<n;i++)put(p[i]);}
 void feed(const Text& s){feed(s.data(),s.size());}
 // Call when no more output is immediately available: the visible rows are
 // then complete and unfinished lines may be parsed without waiting for LF.
 void settle(){for(int i=0;i<height;i++)if(dirty[i])parse(i);}
 void finish(){settle();for(int i=0;i<height;i++)emit(i);}
private:
 enum Mode{Normal,Escape,Csi,Osc,OscEscape,Skip};
 int cols,height;bool lfReturns;
 std::vector<Text> grid,last;std::vector<bool> dirty;
 int row=0,col=0;Mode mode=Normal;std::vector<int> args;bool privateMode=false;
 static bool wide(wchar_t c){unsigned u=(unsigned)c;return (u>=0x1100&&u<=0x115f)||(u>=0x2e80&&u<=0xa4cf)||(u>=0xac00&&u<=0xd7a3)||(u>=0xf900&&u<=0xfaff)||(u>=0xfe30&&u<=0xfe6f)||(u>=0xff00&&u<=0xff60)||(u>=0xffe0&&u<=0xffe6);}
 Text text(int r)const{Text o;for(wchar_t c:grid[r])if(c)o+=c;while(!o.empty()&&o.back()==L' ')o.pop_back();return o;}
 void parse(int r){double v;if(onPercent&&parsePercent(text(r),v))onPercent(v);}
 void emit(int r){
  if(!dirty[r])return;
  dirty[r]=false;Text t=text(r);
  if(t.empty()||t==last[r])return;
  last[r]=t;if(onLine)onLine(t);
 }
 void leave(int r){if(dirty[r]){parse(r);emit(r);}}
 void scroll(){grid.erase(grid.begin());grid.emplace_back();last.erase(last.begin());last.emplace_back();dirty.erase(dirty.begin());dirty.push_back(false);}
 void down(){leave(row);if(row==height-1)scroll();else{row++;if(lfReturns){grid[row].clear();last[row].clear();dirty[row]=false;}}}
 void move(int r,int c){r=std::max(0,std::min(height-1,r));c=std::max(0,std::min(cols-1,c));if(r!=row)leave(row);row=r;col=c;}
 void erase(int r,int from,int to){Text& g=grid[r];to=std::min(to,(int)g.size());for(int i=std::max(0,from);i<to;i++)g[i]=L' ';}
 int arg(size_t i,int fallback)const{return i<args.size()&&args[i]>0?args[i]:fallback;}
 void print(wchar_t c){
  int w=wide(c)?2:1;
  if(col+w>cols){down();col=0;}
  Text& g=grid[row];
  if((int)g.size()<col+w)g.resize(col+w,L' ');
  g[col]=c;if(w==2)g[col+1]=0;
  col+=w;dirty[row]=true;
 }
 void control(wchar_t f){
  int n=arg(0,1);
  switch(f){
   case L'A':move(row-n,col);break;
   case L'B':move(row+n,col);break;
   case L'C':move(row,col+n);break;
   case L'D':move(row,std::min(col,cols)-n);break;
   case L'E':move(row+n,0);break;
   case L'F':move(row-n,0);break;
   case L'G':move(row,n-1);break;
   case L'd':move(n-1,col);break;
   case L'H':case L'f':move(n-1,arg(1,1)-1);break;
   case L'X':erase(row,col,col+n);break;
   case L'K':{int k=arg(0,0);erase(row,k==0?col:0,k==1?col+1:cols);break;}
   case L'J':{
    int k=arg(0,0);
    if(k==0){erase(row,col,cols);for(int i=row+1;i<height;i++){leave(i);grid[i].clear();last[i].clear();}}
    if(k==2||k==3)for(int i=0;i<height;i++){leave(i);grid[i].clear();last[i].clear();}
    break;}
   default:break; // colours, cursor visibility and modes carry no text
  }
 }
 void put(wchar_t c){
  switch(mode){
   case Escape:
    if(c==L'['){mode=Csi;args.clear();privateMode=false;}
    else if(c==L']'||c==L'P'||c==L'_'||c==L'^')mode=Osc;
    else if(c==L'('||c==L')'||c==L'#')mode=Skip;
    else mode=Normal;
    return;
   case Skip:mode=Normal;return;
   case Osc:if(c==7)mode=Normal;else if(c==27)mode=OscEscape;return;
   case OscEscape:mode=c==L'\\'?Normal:Osc;return;
   case Csi:
    if(digit(c)){if(args.empty())args.push_back(0);if(args.back()<10000)args.back()=args.back()*10+(c-L'0');}
    else if(c==L';'){if(args.empty())args.push_back(0);args.push_back(0);}
    else if(c>=0x3c&&c<=0x3f)privateMode=true;
    else if(c>=0x40&&c<=0x7e){mode=Normal;if(!privateMode)control(c);}
    else if(c==27)mode=Escape;
    return;
   case Normal:break;
  }
  if(c==27){mode=Escape;return;}
  if(c==L'\r'){if(dirty[row])parse(row);col=0;return;}
  if(c==L'\n'){down();if(lfReturns)col=0;return;}
  if(c==8){if(col>0)col--;return;}
  if(c==L'\t'){do print(L' ');while(col%8&&col<cols);return;}
  if(c<32||c==127||c==0xfeff)return;
  print(c);
 }
};

// ETA from real progress only. available=false means "still calculating".
class Eta {
public:
 void reset(double now){start=now;lastTime=now;lastPercent=-1;rate=0;moves=0;interval=0;}
 // now is monotonic seconds.
 void update(double now,double percent){
  if(!(percent>=0&&percent<=100))return;
  if(lastPercent<0){lastPercent=percent;lastTime=now;return;}
  if(percent<lastPercent-5){reset(now);lastPercent=percent;return;} // tool began a new pass
  double gain=percent-lastPercent,dt=now-lastTime;
  if(gain<=0||dt<0.2)return; // merge bursts; do not divide by a tiny interval
  double sample=gain/dt;
  double alpha=1-std::exp(-dt/15.0);
  rate=moves==0?sample:rate+alpha*(sample-rate);
  interval=moves==0?dt:interval+alpha*(dt-interval);
  moves++;lastPercent=percent;lastTime=now;
 }
 bool get(double now,double& seconds)const{
  if(lastPercent<1.0||lastPercent>=100.0||moves<2||now-start<5.0||!(rate>0))return false;
  double idle=now-lastTime;
  if(idle>std::max(30.0,interval*6))return false; // stalled: an old rate is no longer honest
  double effective=rate;
  if(idle>interval*2)effective=rate*(interval*2)/idle;
  double v=(100.0-lastPercent)/effective;
  if(!std::isfinite(v)||v<0||v>7*86400.0)return false;
  seconds=v;return true;
 }
private:
 double start=0,lastTime=0,lastPercent=-1,rate=0,interval=0;int moves=0;
};

inline Text formatBytes(double n){
 const wchar_t* units[]={L"B",L"KB",L"MB",L"GB",L"TB"};int u=0;
 while(n>=1024&&u<4){n/=1024;u++;}
 wchar_t b[48];std::swprintf(b,48,u==0?L"%.0f %ls":u<3?L"%.1f %ls":L"%.2f %ls",n,units[u]);return b;
}
inline Text formatClock(Big seconds){
 wchar_t b[48];std::swprintf(b,48,L"%02llu:%02llu:%02llu",seconds/3600,seconds/60%60,seconds%60);return b;
}
inline Text formatEta(double seconds){
 if(seconds<10)return L"不到 10 秒";
 Big s=(Big)(seconds/10+0.5)*10;
 if(s<60)return L"約 "+std::to_wstring(s)+L" 秒";
 if(s<3600)return L"約 "+std::to_wstring(s/60)+L" 分"+(s%60?L" "+std::to_wstring(s%60)+L" 秒":L"鐘");
 return L"約 "+std::to_wstring(s/3600)+L" 小時 "+std::to_wstring(s/60%60)+L" 分";
}
// Which wording belongs to which state. Kept here, free of Windows types, so the
// build host can test that a chosen shutdown is never described as a restart.
enum class Choice{None,Reboot,Shutdown};
enum class Work{Other,Capture,Apply};
inline Work workOf(const Text& args){
 if(args.find(L"/CaptureDir:")!=Text::npos||args.find(L"capture ")==0||args.find(L"append ")==0)return Work::Capture;
 if(args.find(L"/ApplyDir:")!=Text::npos||args.find(L"apply ")==0)return Work::Apply;
 return Work::Other;
}
inline Text activityText(Work w){
 return w==Work::Capture?L"正在分析／壓縮系統檔案…":w==Work::Apply?L"正在解析／寫入系統檔案…":L"正在處理磁碟與系統設定…";
}
inline Text powerBanner(Choice c){return c==Choice::Shutdown?L"正在安全關機，請稍候…":c==Choice::Reboot?L"正在重新開機，請稍候…":L"";}
inline Text shutdownLabel(Choice c){return c==Choice::Shutdown?L"正在安全關機…":L"安全關機";}
inline Text rebootLabel(Choice c,bool automatic,bool paused,int remaining){
 if(c==Choice::Reboot)return L"正在重新開機…";
 if(c==Choice::Shutdown)return L"立即重新開機";
 if(!automatic)return L"重新開機";
 return paused?Text(L"立即重新開機（倒數已暫停）"):L"立即重新開機（"+std::to_wstring(std::max(0,remaining))+L" 秒後自動重開）";
}
inline Text captureLine(bool pseudoConsole,const Text& reason){return pseudoConsole?Text(L"CAPTURE mode=conpty"):L"CAPTURE mode=pipe (reason="+reason+L")";}
inline Text formatPercent(double p){
 // Truncate: never display 100.0% before the tool actually reports it.
 int tenths=(int)(p*10+1e-6);wchar_t b[24];std::swprintf(b,24,L"%d.%d%%",tenths/10,tenths%10);return b;
}
}
#endif
