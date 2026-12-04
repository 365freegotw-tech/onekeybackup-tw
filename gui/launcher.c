#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
static LRESULT CALLBACK fallback_proc(HWND window,UINT message,WPARAM w,LPARAM l) {
    if(message==WM_CLOSE || (message==WM_COMMAND && LOWORD(w)==IDOK)) {DestroyWindow(window);return 0;}
    if(message==WM_DESTROY) {PostQuitMessage(0);return 0;}
    return DefWindowProcW(window,message,w,l);
}
static void fallback(const wchar_t *body,const wchar_t *title) {
    wchar_t fontpath[MAX_PATH];GetModuleFileNameW(NULL,fontpath,MAX_PATH);
    wchar_t *end=wcsrchr(fontpath,L'\\');if(end)wcscpy(end,L"\\gui\\ui-font.ttf");
    int loaded=AddFontResourceExW(fontpath,FR_PRIVATE,0);
    WNDCLASSW wc={0};wc.lpfnWndProc=fallback_proc;wc.hInstance=GetModuleHandleW(NULL);
    wc.lpszClassName=L"OKBTW-MissingRuntime";wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    RegisterClassW(&wc);
    HDC dc=GetDC(NULL);int height=-MulDiv(12,GetDeviceCaps(dc,LOGPIXELSY),72);ReleaseDC(NULL,dc);
    HFONT font=CreateFontW(height,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,loaded?L"OKBTW UI":L"MingLiU");
    RECT r={0,0,640,240};AdjustWindowRect(&r,WS_CAPTION|WS_SYSMENU,FALSE);
    HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,title,WS_CAPTION|WS_SYSMENU,(GetSystemMetrics(SM_CXSCREEN)-(r.right-r.left))/2,(GetSystemMetrics(SM_CYSCREEN)-(r.bottom-r.top))/2,r.right-r.left,r.bottom-r.top,NULL,NULL,wc.hInstance,NULL);
    HWND label=CreateWindowExW(0,L"STATIC",body,WS_CHILD|WS_VISIBLE|SS_LEFT,20,20,600,155,window,NULL,wc.hInstance,NULL);
    HWND button=CreateWindowExW(0,L"BUTTON",L"確定",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,510,182,105,42,window,(HMENU)IDOK,wc.hInstance,NULL);
    SendMessageW(label,WM_SETFONT,(WPARAM)font,TRUE);SendMessageW(button,WM_SETFONT,(WPARAM)font,TRUE);
    ShowWindow(window,SW_SHOW);SetForegroundWindow(window);SetFocus(button);
    MSG msg;while(GetMessageW(&msg,NULL,0,0)>0) {if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    DeleteObject(font);if(loaded)RemoveFontResourceExW(fontpath,FR_PRIVATE,0);
}
/* Native XP SP3 entry: a managed entry cannot display its own missing-CLR error. */
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,LPWSTR args,int show) {
    wchar_t path[MAX_PATH], clr[MAX_PATH], command[2*MAX_PATH+40];
    STARTUPINFOW si={0}; PROCESS_INFORMATION pi={0};
    (void)instance;(void)previous;(void)args;(void)show;
    GetWindowsDirectoryW(clr,MAX_PATH);
    wcscat(clr,L"\\Microsoft.NET\\Framework\\v4.0.30319\\clr.dll");
    if(GetFileAttributesW(clr)==INVALID_FILE_ATTRIBUTES) {
        fallback(L"這台電腦沒有安裝 .NET Framework 4.0，無法開啟視窗版。\n\n請改用 OneKeyBackup.cmd。\n簡易版不需要安裝 .NET。",L"OneKeyBackup TW");
        return 4;
    }
    GetModuleFileNameW(NULL,path,MAX_PATH);
    wchar_t *slash=wcsrchr(path,L'\\'); if(!slash)return 2;
    *slash=0; wcscat(path,L"\\gui\\OneKeyBackup.GUI.exe");
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES) {
        fallback(L"視窗版檔案不完整。請重新解壓縮整個資料夾，或改用 OneKeyBackup.cmd。",L"OneKeyBackup TW");return 2;
    }
    /* No command-line operation switches: every destructive action requires the UI. */
    swprintf(command,sizeof(command)/sizeof(command[0]),L"\"%ls\"",path);
    si.cb=sizeof(si);
    if(!CreateProcessW(path,command,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)) {
        fallback(L"視窗版未能開啟。請改用 OneKeyBackup.cmd。",L"OneKeyBackup TW");return 2;
    }
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 0;
}
