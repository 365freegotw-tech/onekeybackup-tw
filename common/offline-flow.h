// OneKeyBackup TW — keelungIT — MIT
// Result screens and the only places that restart or shut down the computer.
// Included after the platform's I/O and process helpers.
static S describe(wchar_t d,const wchar_t* role){S p=S(1,d)+L":\\";return p+L"（"+role+L"｜"+okbui::capacity(p,false)+L"）";}
static S elapsed(){return okbprog::formatClock((GetTickCount64()-okbui::state.started)/1000);}
static void restart(okbui::Choice c){
 if(c==okbui::Choice::Shutdown){
  try{if(run(sys(L"wpeutil.exe"),L"shutdown")==0)return;}catch(const std::exception&){}
  okbui::change([](okbui::Shared& s){s.choice=okbui::Choice::Reboot;}); // shutdown failed: say what happens now
 }
 // A finished job stays finished even if this request fails: returning ends the
 // offline shell, which restarts the computer as well.
 try{run(sys(L"wpeutil.exe"),L"reboot");}catch(const std::exception&){}
}
// Without a window this is exactly the former behaviour: wait, then restart.
static void leave(okbui::End e,const S& headline,const std::vector<S>& lines,int seconds){
 okbui::Choice c=okbui::finish(e,headline,lines,seconds);
 if(c==okbui::Choice::None)Sleep((DWORD)seconds*1000);
 restart(c);
}
static void leaveSuccess(const S& headline,std::vector<S> lines){
 lines.push_back(L"總耗時："+elapsed());lines.push_back(L"完整紀錄："+logpath);
 leave(okbui::End::Success,headline,lines,20);
}
static void leaveFailure(const char* code,bool formatted){
 okbui::change([](okbui::Shared& s){
  if(s.checkState==okbui::Check::Busy){s.checkState=okbui::Check::Failed;s.check=L"失敗（詳見說明）";}
  else if(s.checkState==okbui::Check::Waiting)s.check=L"未執行（作業已中止）";});
 std::vector<S> lines{L"原因："+okbui::explain(code)};
 S where=logpath.empty()?S():L"完整紀錄："+logpath;
 if(!destructive){
  lines.push_back(L"原有系統磁碟與既有備份檔未受影響。");
  lines.push_back(L"可以重新開機回到 Windows；若要先查看原因，請按「暫停倒數」。");
  if(!where.empty())lines.push_back(where);
  leave(okbui::End::Failure,L"作業未完成，沒有變更您的系統",lines,20);return;
 }
 lines.push_back(formatted?L"系統槽已完成格式化但還原中斷，原始備份映像仍完整保留於 "+S(1,root[0])+L" 槽。":L"系統槽格式化沒有正常完成，原始備份映像仍完整保留於 "+S(1,root[0])+L" 槽。");
 lines.push_back(L"備份映像位置："+root+L"\\images.wim");
 lines.push_back(L"已停用自動重新開機。Windows 目前可能無法啟動，請先保留這個畫面並尋求協助。");
 lines.push_back(where);
 log(L"Restore failed after format. Staying offline; recover using preserved WIM.");
 okbui::Choice c=okbui::finish(okbui::End::Destroyed,L"還原未完成，請勿刪除備份檔",lines,0);
 if(c==okbui::Choice::None)run(sys(L"cmd.exe"),L"/k");else restart(c);
}
