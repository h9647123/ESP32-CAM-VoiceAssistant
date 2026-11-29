#pragma once
#include <string>
#include <cctype>
// A complete HTTP upgrade is required before any microphone frame is sent.
// Incremental parsing tolerates fragmented reads without treating a timeout
// halfway through a header as a successful WebSocket connection.
struct CamWsUpgrade {
  std::string line,expected;
  size_t bytes=0;int status=0;bool done=false,failed=false;
  bool upgrade=false,connection=false,accept=false;
  explicit CamWsUpgrade(const char* key):expected(key) {}
  static std::string trim(std::string s) {
    size_t a=0,b=s.size();while(a<b && std::isspace((unsigned char)s[a]))++a;
    while(b>a && std::isspace((unsigned char)s[b-1]))--b;return s.substr(a,b-a);
  }
  static std::string lower(std::string s){for(char& c:s)c=char(std::tolower((unsigned char)c));return s;}
  void feed(char c) {
    if(done || failed)return;
    if(++bytes>4096){failed=true;return;}
    if(c=='\r')return;
    if(c!='\n'){if(line.size()>=1024)failed=true;else line+=c;return;}
    if(!status) {
      if(line.size()<12 || (line.substr(0,9)!="HTTP/1.1 " && line.substr(0,9)!="HTTP/1.0 ") ||
          !std::isdigit((unsigned char)line[9]) || !std::isdigit((unsigned char)line[10]) || !std::isdigit((unsigned char)line[11]))failed=true;
      else status=(line[9]-'0')*100+(line[10]-'0')*10+(line[11]-'0');
    } else if(line.empty())done=true;
    else {
      auto at=line.find(':');
      if(at!=std::string::npos) {
        auto name=lower(trim(line.substr(0,at))),value=trim(line.substr(at+1));
        if(name=="upgrade")upgrade=lower(value)=="websocket";
        if(name=="connection") {
          const auto v=lower(value);size_t begin=0;
          while(begin<v.size()) {auto end=v.find(',',begin);if(end==std::string::npos)end=v.size();
            if(trim(v.substr(begin,end-begin))=="upgrade")connection=true;begin=end+1;}
        }
        if(name=="sec-websocket-accept")accept=value==expected;
      }
    }
    line.clear();
  }
  bool valid()const{return done && !failed && status==101 && upgrade && connection && accept;}
};
