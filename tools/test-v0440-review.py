"""Host regression of extracted production input, history, HTML and auth policies."""
from pathlib import Path
import os,re,subprocess
from host_toolchain import host_compiler
root=Path(__file__).resolve().parents[1]
out=root/'validation/20261129-v0440/host';out.mkdir(parents=True,exist_ok=True)
ino=(root/'VoiceAssistant/VoiceAssistant.ino').read_text(encoding='utf-8')
storage=(root/'VoiceAssistant/cam_chat_storage.h').read_text(encoding='utf-8')
def function(source,pattern):return re.search(pattern+r'.*?\n\}',source,re.S).group()
poll=function(ino,r'static void pollSerial\(\) \{')
recover=function(storage,r'static bool chatRecoverFile\(')
escape=function(ino,r'static String camHtmlEscape\(')
auth=re.search(r'debugWeb.addMiddleware\((\[\].*?)\n    \);',ino,re.S)
# Exact lambda body ends with }); on one line.
start=ino.index('debugWeb.addMiddleware(')+len('debugWeb.addMiddleware(')
end=ino.index('\n    });',start)
auth=ino[start:end]+'\n    }'
code=r"""
#include "Arduino.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <map>
#include <functional>
static constexpr size_t SERIAL_LINE_MAX_BYTES=2176;
static String serialLine;static bool camUsbEditPending=false;
static std::vector<String> commands;
static void handleCommand(const String& s){commands.push_back(s);}
static struct {String input;size_t at=0;int available(){return at<input.size();}char read(){return input[at++];}void println(const char*){}}Serial;
namespace fs {class FS {public:std::map<std::string,std::string> files;bool exists(const String& p){return files.count(p);}
bool rename(const String& a,const String& b){if(!exists(a)||exists(b))return false;files[b]=files[a];files.erase(a);return true;}};}
static String debugWebPassword="temporary-password";
static constexpr int HTTP_GET=0,HTTP_HEAD=1,HTTP_POST=2,DIGEST_AUTH=1;
struct Middleware {using Callback=std::function<bool()>;};
struct WebServer {
 bool valid=false;int status=0,verb=HTTP_GET;String origin,site;
 void sendHeader(const char*,const char*){}
 bool authenticate(const char* user,const char* password){assert(String(user)=="cam"&&String(password)==debugWebPassword);return valid;}
 void requestAuthentication(int method,const char*,const char*){assert(method==DIGEST_AUTH);status=401;}
 void send(int code,const char*,const char*){status=code;}
 int method(){return verb;}String hostHeader(){return "192.168.1.2";}
 String header(const char* name){return String(name)=="Origin"?origin:site;}
};
"""+poll+'\n'+recover+'\n'+escape+'\nstatic auto gate='+auth+r""";
int main(){
 camUsbEditPending=true;
 Serial.input=std::string(SERIAL_LINE_MAX_BYTES+1,'x')+"y\r\nusb status\n";pollSerial();
 assert(!camUsbEditPending&&commands.size()==1&&commands[0]=="usb status");
 commands.clear();Serial.input="y\r\n";Serial.at=0;pollSerial();assert(commands.size()==1&&commands[0]=="y");
 commands.clear();Serial.input=std::string(SERIAL_LINE_MAX_BYTES+1,'x');Serial.at=0;pollSerial();
 Serial.input="usb mode edit\ny\n";Serial.at=0;pollSerial();assert(commands.size()==1&&commands[0]=="y");
 puts("PASS serial: overflow discards whole CRLF line and cancels confirmation, partial reads stay discarded, next complete line works");
 fs::FS store;const String path="/chat/session6.jsonl";store.files[path+".bak"]="previous";
 auto old=store.files;assert(chatRecoverFile(store,path)&&store.files==old&&!store.exists(path));
 store.files[path+".tmp"]="partial";old=store.files;assert(!chatRecoverFile(store,path)&&store.files==old);
 store.files[path]="current";old=store.files;assert(chatRecoverFile(store,path)&&store.files==old);
 puts("PASS history: external deletion not resurrected, interrupted replacement blocks overwrite, existing primary retained");
 assert(camHtmlEscape("<img src=x onerror='x'>&\"")=="&lt;img src=x onerror=&#39;x&#39;&gt;&amp;&quot;");
 puts("PASS HTML: tag, ampersand and quote escaping");
 WebServer server;unsigned invoked=0;auto next=[&](){++invoked;return true;};
 gate(server,next);assert(server.status==401&&!invoked);
 server.valid=true;gate(server,next);assert(invoked==1);
 server.verb=HTTP_POST;server.origin="http://evil.invalid";gate(server,next);assert(server.status==403&&invoked==1);
 server.origin="http://192.168.1.2";gate(server,next);assert(invoked==2);
 server.site="cross-site";gate(server,next);assert(invoked==2);
 debugWebPassword="";gate(server,next);assert(server.status==401&&invoked==2);
 puts("PASS auth: unauthorized rejected, authenticated allowed, foreign POST rejected, same-origin POST allowed, stopped password rejected");
}
"""
(out/'review.cpp').write_text(code,encoding='utf-8')
host=root/'.build-host';host.mkdir(parents=True,exist_ok=True);env=os.environ.copy()
for name in ['tmp','global-cache','local-cache']:(host/name).mkdir(parents=True,exist_ok=True)
for k,v in [('TEMP','tmp'),('TMP','tmp'),('ZIG_GLOBAL_CACHE_DIR','global-cache'),('ZIG_LOCAL_CACHE_DIR','local-cache')]:env[k]=str(host/v)
r=subprocess.run([*host_compiler(),'-std=c++17','-I',str(root/'tools/host-tests'),str(out/'review.cpp'),'-o',str(out/'review.exe')],env=env,capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stderr)
r=subprocess.run([str(out/'review.exe')],capture_output=True,text=True);(out/'results.log').write_text(r.stdout+r.stderr,encoding='utf-8');print(r.stdout);r.check_returncode()
page=(root/'VoiceAssistant/debug_page.h').read_text(encoding='utf-8')
assert '.map(n=>`<option>${n}</option>`)' not in page
assert page.count('new Option(n,n)')==4
setup=ino[ino.index('void setup() {'):ino.index('void loop() {')]
assert 'return;' not in setup
assert 'if(!initMic()){setState' in ino and 'camUsbBegin();' in setup
print('PASS static integration: safe option construction, no setup early return, recording initialization retry')
