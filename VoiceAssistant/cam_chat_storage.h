#pragma once

static bool chatSessionOnTf() { return cfg.currentSession > INTERNAL_SESSION_COUNT; }
static String chatTfBoundIdentity;
static bool chatStorageNotice=false,chatHistoryUnsaved=false;
static fs::FS& chatStore() {
  return chatSessionOnTf() ? static_cast<fs::FS&>(SD_MMC) : static_cast<fs::FS&>(SPIFFS);
}
static bool chatStorageFailure() {
  chatStorageNotice=true;chatHistoryUnsaved=true;
  lastError=uiText(chatSessionOnTf()?"TF会话未保存：检查原卡和空间":"Flash会话未保存：检查空间或历史完整性",
      "Chat storage unavailable: check original TF card and free space",
      "Chat storage unavailable: check original TF card and free space");
  footerStatusDetail=lastError;
  Serial.println("[ChatHist] storage unavailable; RAM and original files retained");
  return false;
}
// A marker distinguishes hot-swapped cards without depending on an SDK-private CID.
static String chatReadTfIdentity() {
  if (!camMountSd() || !(SD_MMC.exists("/chat") || SD_MMC.mkdir("/chat"))) return String();
  const char* path="/chat/.voiceassistant-card";
  if (!SD_MMC.exists(path)) {
    char id[17];snprintf(id,sizeof(id),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
    File out=SD_MMC.open(path,FILE_WRITE);
    const bool ok=out && out.write((const uint8_t*)id,16)==16;out.flush();out.close();
    if (!ok) return String();
  }
  File in=SD_MMC.open(path,FILE_READ);
  if (!in || in.size()!=16) {in.close();return String();}
  char id[17]={};const bool ok=in.read((uint8_t*)id,16)==16;in.close();
  if (!ok) return String();
  for (unsigned i=0;i<16;++i) if (!((id[i]>='0'&&id[i]<='9')||(id[i]>='a'&&id[i]<='f'))) return String();
  return String(id);
}
static bool chatStorageReady() {
  if (!chatSessionOnTf()) {const bool ready=initFileSystem();if(ready && !chatHistoryUnsaved)chatStorageNotice=false;return ready;}
  const String identity=chatReadTfIdentity();
  if (!identity.length() || (chatTfBoundIdentity.length() && identity!=chatTfBoundIdentity)) return chatStorageFailure();
  chatTfBoundIdentity=identity;if(!chatHistoryUnsaved)chatStorageNotice=false;return true;
}

// A missing main file may be an intentional PC deletion. Never resurrect .bak
// implicitly. If a pending .tmp also exists, keep all files and refuse saving;
// recovery requires explicitly restoring the desired .bak using a computer.
static bool chatRecoverFile(fs::FS& store,const String& path) {
  const String backup=path+".bak";
  return store.exists(path) || !store.exists(backup) || !store.exists(path+".tmp");
}
static bool chatCommitFile(fs::FS& store,const String& path) {
  const String backup=path+".bak",temp=path+".tmp";
  if (store.exists(backup) && !store.remove(backup)) return false;
  const bool hadOriginal=store.exists(path);
  if (hadOriginal && !store.rename(path,backup)) return false;
  if (!store.rename(temp,path)) {
    if (hadOriginal) store.rename(backup,path);
    return false;
  }
  // Retain the previous committed generation for diagnosis/recovery. It is
  // replaced only when the next complete temporary file is ready to commit.
  return true;
}
