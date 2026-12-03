// OneKeyBackup TW — keelungIT — MIT
// Included after the platform's identity, I/O and process helpers.
#include <regex>
static S bootVolume, bootMount, bootStore, bootRollback;
static std::string readBootText(const S& path){
 HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 require(h!=INVALID_HANDLE_VALUE,"BCD output unavailable");
 std::string b(65536,0);DWORD n=0;BOOL ok=ReadFile(h,b.data(),(DWORD)b.size(),&n,0);CloseHandle(h);
 require(ok&&n<b.size(),"BCD output read failed");b.resize(n);
 // BCDEdit may redirect OEM text or UTF-16. Identifiers/element names are ASCII.
 std::string a;for(unsigned char c:b)if(c&&c<128)a+=(char)c;return a;
}
static std::string bcdOutput(const S& args){
 S p=root+L"\\scratch\\bcd-output.txt";
 SECURITY_ATTRIBUTES sa{sizeof(sa),0,TRUE};
 HANDLE f=CreateFileW(p.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 require(f!=INVALID_HANDLE_VALUE,"BCD output create failed");
 S exe=sys(L"bcdedit.exe"),cmd=quote(exe)+L" "+args;
 STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;
 si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);si.hStdOutput=f;si.hStdError=f;PROCESS_INFORMATION pi{};
 BOOL ok=CreateProcessW(exe.c_str(),cmd.data(),0,0,TRUE,0,0,0,&si,&pi);
 if(!ok){CloseHandle(f);require(false,"BCD query launch failed");}
 CloseHandle(pi.hThread);WaitForSingleObject(pi.hProcess,INFINITE);DWORD rc=1;
 GetExitCodeProcess(pi.hProcess,&rc);CloseHandle(pi.hProcess);CloseHandle(f);
 require(rc==0,"BCD query failed");return readBootText(p);
}
static S bootDefault(const S& storeArgs){
 std::string out=bcdOutput(storeArgs+L" /enum {bootmgr} /v");std::smatch m;
 require(std::regex_search(out,m,std::regex("(^|[\\r\\n])[ \\t]*default[ \\t]+(\\{[0-9a-fA-F-]{36}\\})")),"Windows default entry unavailable");
 std::string id=m[2];return S(id.begin(),id.end());
}
static void validateBootCopies(){
 for(auto file:{L"okb.wim",L"boot.sdi"}){
  S name=file,p=root+L"\\boot\\"+name;
  S expected=ini(root+L"\\config.ini",(name==L"okb.wim")?L"BootWimSha256":L"BootSdiSha256");
  require(expected.size()==64&&exists(p)&&equal(hash(p),expected),"boot backup missing or SHA256 mismatch");
 }
}
static void prepareBootRestore(){
 validateBootCopies();S cfg=root+L"\\config.ini",wanted=ini(cfg,L"BcdPartition");
 require(!wanted.empty(),"BCD partition identity missing; reinstall offline environment");
 wchar_t volume[MAX_PATH];HANDLE find=FindFirstVolumeW(volume,MAX_PATH);require(find!=INVALID_HANDLE_VALUE,"volume enumeration failed");
 unsigned matches=0;
 do {S v=volume;S device=v.substr(0,v.size()-1);if(equal(okbBootIdentity(device),wanted)){bootVolume=v;matches++;}}while(FindNextVolumeW(find,volume,MAX_PATH));
 FindVolumeClose(find);require(matches==1,"BCD partition identity ambiguous");
 wchar_t paths[4096];DWORD needed=0;
 require(GetVolumePathNamesForVolumeNameW(bootVolume.c_str(),paths,4096,&needed),"BCD mount paths unavailable");
 S mount;
 for(const wchar_t* p=paths;*p;p+=wcslen(p)+1)if(wcslen(p)==3&&p[1]==L':'){mount=p;break;}
 if(mount.empty()){
  DWORD used=GetLogicalDrives();
  for(wchar_t d=L'Z';d>=L'G';d--)if(d!=L'X'&&!(used&(1UL<<(d-L'A')))){
   mount=S(1,d)+L":\\";require(SetVolumeMountPointW(mount.c_str(),bootVolume.c_str()),"cannot mount BCD partition");bootMount=mount;break;
  }
 }
 require(!mount.empty(),"no letter available for BCD partition");
 S relative=ini(cfg,L"BcdRelativePath");
 require(relative==L"EFI\\Microsoft\\Boot\\BCD"||relative==L"Boot\\BCD","invalid BCD store path");
 bootStore=mount+relative;require(exists(bootStore),"original BCD store missing");
 S args=L"/store "+quote(bootStore);
 S before=bootDefault(args),system=bootDefault(L"");
 require(equal(before,system),"system BCD and recorded BCD default differ");
 S boot=ini(cfg,L"BootId");
 require(std::regex_match(boot,std::wregex(L"\\{[0-9a-fA-F-]{36}\\}")),"invalid offline boot identifier");
 S ram=ini(cfg,L"RamdiskId");
 require(std::regex_match(ram,std::wregex(L"\\{[0-9a-fA-F-]{36}\\}")),"invalid ramdisk identifier before format");
 // Both views must contain this installation's unique loader before exporting.
 bcdOutput(args+L" /enum "+boot+L" /v");bcdOutput(L"/enum "+boot+L" /v");
 bcdOutput(args+L" /enum "+ram+L" /v");
 bootRollback=root+L"\\boot\\bcd-before-restore-"+id;
 require(run(sys(L"bcdedit.exe"),L"/export "+quote(bootRollback))==0,"BCD export failed before restore");
 require(equal(bootDefault(L"/store "+quote(bootRollback)),before),"BCD export default mismatch");
 log(L"BCD protected before format; Windows default="+before+L" store="+bootStore);
}
static void restoreBootFiles(const S& src){
 S cfg=root+L"\\config.ini",folder=src+L"OneKeyBackup",dest=folder+L"\\boot";
 require(CreateDirectoryW(folder.c_str(),0)||GetLastError()==ERROR_ALREADY_EXISTS,"boot folder create failed");
 require(CreateDirectoryW(dest.c_str(),0)||GetLastError()==ERROR_ALREADY_EXISTS,"boot directory create failed");
 validateBootCopies();
 for(auto file:{L"okb.wim",L"boot.sdi"}){
  S from=root+L"\\boot\\"+file,to=dest+L"\\"+file;
  require(CopyFileW(from.c_str(),to.c_str(),FALSE),"restore boot file copy failed");
  require(equal(hash(from),hash(to)),"restored boot file SHA256 mismatch");
 }
 S boot=ini(cfg,L"BootId"),ram=ini(cfg,L"RamdiskId");
 require(std::regex_match(ram,std::wregex(L"\\{[0-9a-fA-F-]{36}\\}")),"invalid ramdisk identifier");
 S args=L"/store "+quote(bootStore),before=bootDefault(args);
 try {
  auto set=[&](const S& target,const S& name,const S& value){require(run(sys(L"bcdedit.exe"),args+L" /set "+target+L" "+name+L" "+quote(value))==0,"BCD boot repair failed");};
  set(ram,L"ramdisksdidevice",L"partition="+src.substr(0,2));
  set(ram,L"ramdisksdipath",L"\\OneKeyBackup\\boot\\boot.sdi");
  for(auto name:{L"device",L"osdevice"})set(boot,name,L"ramdisk=["+src.substr(0,2)+L"]\\OneKeyBackup\\boot\\okb.wim,"+ram);
  require(equal(bootDefault(args),before),"Windows default changed during BCD repair");
 }catch(...){
  DWORD rc=run(sys(L"bcdedit.exe"),L"/import "+quote(bootRollback));
  require(rc==0&&equal(bootDefault(args),before),"BCD rollback failed; stay offline and recover from recorded export");
  log(L"BCD automatically rolled back to pre-restore export");throw;
 }
 log(L"Boot files restored from data disk and BCD ramdisk entries rebuilt; Windows default preserved");
 if(!bootMount.empty()){DeleteVolumeMountPointW(bootMount.c_str());bootMount.clear();}
}
static S captureExclusions(){
 S p=root+L"\\scratch\\capture.ini";
 write(p,"[ExclusionList]\r\n\\$ntfs.log\r\n\\hiberfil.sys\r\n\\pagefile.sys\r\n\\swapfile.sys\r\n\\System Volume Information\r\n\\RECYCLER\r\n\\$RECYCLE.BIN\r\n\\Windows\\CSC\r\n\\OneKeyBackup\\boot\r\n");
 return p;
}
