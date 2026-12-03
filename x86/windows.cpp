// OneKeyBackup TW x86 Windows-side task launcher — keelungIT — MIT
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cwchar>
using S=std::wstring;
using U=unsigned long long;
static S num(U n){return std::to_wstring(n);}
static S part(wchar_t letter){
 S p=L"\\\\.\\";p+=letter;p+=L":";
 HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
 if(h==INVALID_HANDLE_VALUE)return L"";
 PARTITION_INFORMATION_EX v{};STORAGE_DEVICE_NUMBER dev{};DWORD n=0;
 bool ok=DeviceIoControl(h,IOCTL_DISK_GET_PARTITION_INFO_EX,0,0,&v,sizeof(v),&n,0)
      &&DeviceIoControl(h,IOCTL_STORAGE_GET_DEVICE_NUMBER,0,0,&dev,sizeof(dev),&n,0);
 CloseHandle(h);if(!ok||v.PartitionStyle!=PARTITION_STYLE_MBR)return L"";
 S disk=L"\\\\.\\PhysicalDrive"+num(dev.DeviceNumber);
 h=CreateFileW(disk.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
 if(h==INVALID_HANDLE_VALUE)return L"";
 std::vector<BYTE> bytes(4096);
 ok=DeviceIoControl(h,IOCTL_DISK_GET_DRIVE_LAYOUT_EX,0,0,bytes.data(),(DWORD)bytes.size(),&n,0);
 CloseHandle(h);if(!ok)return L"";
 auto layout=reinterpret_cast<DRIVE_LAYOUT_INFORMATION_EX*>(bytes.data());
 if(layout->PartitionStyle!=PARTITION_STYLE_MBR)return L"";
 wchar_t b[80];swprintf(b,80,L"%08X:%016llX",layout->Mbr.Signature,(unsigned long long)v.StartingOffset.QuadPart);
 return b;
}
static S ini(const S& file,const wchar_t* key){wchar_t b[1024];GetPrivateProfileStringW(L"OKB",key,L"",b,1024,file.c_str());return b;}
static bool exists(const S& path){return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;}
static bool write(const S& path,const S& content){HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);if(h==INVALID_HANDLE_VALUE)return false;DWORD n=0;bool ok=WriteFile(h,content.data(),(DWORD)(content.size()*sizeof(wchar_t)),&n,0)&&n==content.size()*sizeof(wchar_t);FlushFileBuffers(h);CloseHandle(h);return ok;}
static int run(const S& command){S cmd=command;STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(0,cmd.data(),0,0,FALSE,0,0,0,&si,&pi))return -1;CloseHandle(pi.hThread);WaitForSingleObject(pi.hProcess,INFINITE);DWORD rc=1;GetExitCodeProcess(pi.hProcess,&rc);CloseHandle(pi.hProcess);return (int)rc;}
static bool valid(const S& id){if(id.empty()||id.size()>64)return false;for(wchar_t c:id)if(!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'-'||c==L'_'))return false;return true;}
static S autoid(){SYSTEMTIME t;GetLocalTime(&t);wchar_t b[40];swprintf(b,40,L"p%04u%02u%02u-%02u%02u%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);return b;}
static S sha256(const S& path){
 BCRYPT_ALG_HANDLE alg=0;BCRYPT_HASH_HANDLE hash=0;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,0,0)!=0)return L"";
 if(BCryptCreateHash(alg,&hash,0,0,0,0,0)!=0){BCryptCloseAlgorithmProvider(alg,0);return L"";}
 HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0);
 if(f==INVALID_HANDLE_VALUE){BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);return L"";}
 std::vector<BYTE> b(1<<20);DWORD n=0;BOOL ok=TRUE;
 while((ok=ReadFile(f,b.data(),(DWORD)b.size(),&n,0))&&n)if(BCryptHashData(hash,b.data(),n,0)!=0){ok=FALSE;break;}
 BYTE digest[32];if(ok)ok=BCryptFinishHash(hash,digest,32,0)==0;
 CloseHandle(f);BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);
 if(!ok)return L"";
 S out;for(BYTE c:digest){wchar_t x[3];swprintf(x,3,L"%02X",c);out+=x;}return out;
}
int wmain(int argc,wchar_t**argv){
 if(argc==3&&S(argv[1])==L"--identity"&&wcslen(argv[2])==1){S p=part(argv[2][0]);wprintf(L"%ls\n",p.c_str());return p.empty()?1:0;}
 if(argc<2){fwprintf(stderr,L"usage: okb-windows.exe backup [id] [--reboot] | restore <index> [id] [--reboot]\n");return 2;}
 BOOL admin=FALSE;SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID sid=0;
 if(AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&sid)){CheckTokenMembership(0,sid,&admin);FreeSid(sid);}
 if(!admin){fwprintf(stderr,L"Administrator required\n");return 2;}
 HKEY mini=0;if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\MiniNT",0,KEY_READ,&mini)==ERROR_SUCCESS){RegCloseKey(mini);fwprintf(stderr,L"Windows-side program must not run in WinRE\n");return 2;}
 S root=L"D:\\OneKeyBackup",config=root+L"\\config.ini",image=root+L"\\images.wim";
 if(!exists(config)||part(L'C')!=ini(config,L"SystemPartition")||part(L'D')!=ini(config,L"DataPartition")){fwprintf(stderr,L"Partition identity mismatch\n");return 2;}
 S action=argv[1],id=autoid();int index=1;bool reboot=false;
 if(action==L"backup"){
  if(argc>=3&&S(argv[2])!=L"--reboot")id=argv[2];
 }else if(action==L"restore"){
  wchar_t tail=0;if(argc<3||swscanf(argv[2],L"%d%c",&index,&tail)!=1||index<1||index>9999){fwprintf(stderr,L"Invalid index\n");return 2;}
  if(argc>=4&&S(argv[3])!=L"--reboot")id=argv[3];
  if(!exists(image)){fwprintf(stderr,L"WIM missing\n");return 2;}
 }else{fwprintf(stderr,L"Invalid action\n");return 2;}
 for(int i=2;i<argc;i++)if(S(argv[i])==L"--reboot")reboot=true;
 if(!valid(id)||exists(root+L"\\task.ini")||exists(root+L"\\task.running.ini")||exists(root+L"\\results\\"+id+L".json")){fwprintf(stderr,L"Invalid or duplicate task\n");return 2;}
 ULARGE_INTEGER free{},total{};if(!GetDiskFreeSpaceExW(L"C:\\",&free,&total,0)){fwprintf(stderr,L"Cannot read C capacity\n");return 2;}
 U estimate=total.QuadPart-free.QuadPart;if(exists(image))estimate=(estimate*7+9)/10;
 S body=L"[OKB]\r\nId="+id+L"\r\nAction="+action+L"\r\nEstimateBytes="+num(estimate)+L"\r\n";
 if(action==L"restore"){
  S digest=sha256(image);if(digest.size()!=64){fwprintf(stderr,L"WIM hash failed\n");return 2;}
  body+=L"Index="+num(index)+L"\r\nImageSha256="+digest+L"\r\nConfirmSystemPartition="+part(L'C')+L"\r\n";
 }
 S tmp=root+L"\\task.ini.tmp",task=root+L"\\task.ini";
 // INI is UTF-16LE so the Windows profile API and WinRE runner read the same values.
 if(!write(tmp,L"\xFEFF"+body)||!MoveFileExW(tmp.c_str(),task.c_str(),MOVEFILE_WRITE_THROUGH)){fwprintf(stderr,L"Task write failed\n");DeleteFileW(tmp.c_str());return 2;}
 S boot=ini(config,L"BootId");if(boot.empty()||run(L"bcdedit.exe /bootsequence "+boot)!=0){DeleteFileW(task.c_str());fwprintf(stderr,L"BCD bootsequence failed\n");return 2;}
 wprintf(L"Task %ls queued; estimate %llu bytes\n",id.c_str(),estimate);
 if(reboot&&run(L"shutdown.exe /r /t 3")!=0)return 1;
 return 0;
}
