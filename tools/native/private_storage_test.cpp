#include "platforms/linux/blob_store.h"
#include "records/store.h"
#include "records/file.h"
#include "contacts/contacts.h"
#include "messages/history.h"
#include "settings/settings.h"
#include <algorithm>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

using records::Status;
using hoststorage::PrivateFiles;
using hoststorage::Operation;
struct Directory {
  std::string path;
  Directory() {
    char name[] = "/tmp/atlas-private-XXXXXX", resolved[4096];
    assert(mkdtemp(name) && realpath(name, resolved)); path = resolved;
  }
  ~Directory() {
    DIR* d = opendir(path.c_str()); assert(d);
    while (auto* e = readdir(d)) {
      if (!std::strcmp(e->d_name,".") || !std::strcmp(e->d_name,"..")) continue;
      assert(unlink((path + "/" + e->d_name).c_str()) == 0);
    }
    closedir(d); assert(rmdir(path.c_str()) == 0);
  }
  std::string at(const char* name) const { return path + "/" + name; }
};
struct Fault : hoststorage::Faults {
  Operation point = Operation::open;
  int code = 0;
  bool crash = false;
  bool armed = false;
  std::vector<Operation> trace;
  int before(Operation op) override {
    trace.push_back(op);
    if (!armed || op != point) return 0;
    armed = false;
    if (crash) _exit(42);
    return code;
  }
  void arm(Operation op, int e) { point = op; code = e; armed = true; }
};
std::vector<uint8_t> readAll(PrivateFiles& f, const char* name) {
  int h; assert(f.open(name, false, h) == Status::ok);
  std::vector<uint8_t> bytes(65536); size_t n;
  assert(f.read(h, bytes.data(), bytes.size(), n) == Status::ok);
  assert(f.close(h, false) == Status::ok); bytes.resize(n); return bytes;
}
Status stage(PrivateFiles& f, const char* name, const std::vector<uint8_t>& bytes) {
  int h; auto s = f.open(name, true, h); if (s != Status::ok) return s;
  s = f.write(h, bytes.data(), bytes.size()); const auto c = f.close(h, true);
  return s == Status::ok ? c : s;
}
bool commit(PrivateFiles& f, const std::vector<uint8_t>& bytes) {
  const auto s = stage(f, "test.tmp", bytes);
  const auto p = s == Status::ok ? f.publish("test.tmp", "test.rec") : s;
  f.discard("test.tmp"); return p == Status::ok;
}
void containment() {
  Directory d, outside;
  PrivateFiles bad("relative"), absent(d.at("absent").c_str());
  assert(bad.ready() == Status::invalid && absent.ready() == Status::missing);
  assert(access(d.at("absent").c_str(), F_OK) < 0);
  assert(chmod(d.path.c_str(), 0755) == 0);
  { PrivateFiles loose(d.path.c_str()); assert(loose.ready() == Status::readOnly); }
  assert(chmod(d.path.c_str(), 0700) == 0);
  assert(symlink(d.path.c_str(), outside.at("link").c_str()) == 0);
  PrivateFiles ancestor(outside.at("link/child").c_str()), rootLink(outside.at("link").c_str());
  assert(ancestor.ready() == Status::invalid && rootLink.ready() == Status::invalid);
  PrivateFiles files(d.path.c_str()); assert(files.ready() == Status::ok);
  PrivateFiles locked(d.path.c_str()); assert(locked.ready() == Status::conflict);
  int h;
  for (const char* n : {static_cast<const char*>(nullptr), "", ".", "..", "../escape", "/absolute", "sub/file", "bad\\path", "bad\nname"})
    assert(files.open(n, true, h) == Status::invalid && h == -1);
  const std::string longName(64, 'a');
  assert(files.open(longName.c_str(), true, h) == Status::invalid);
  assert(files.open("missing", false, h) == Status::missing);
  assert(symlink(outside.at("secret").c_str(), d.at("link").c_str()) == 0);
  assert(files.open("link", true, h) == Status::invalid);
  files.discard("link"); assert(access(outside.at("secret").c_str(), F_OK) < 0);
  assert(mkfifo(d.at("fifo").c_str(),0600) == 0);
  assert(files.open("fifo", false, h) == Status::invalid);
  assert(stage(files,"hard",{1,2}) == Status::ok);
  assert(link(d.at("hard").c_str(),outside.at("hard").c_str()) == 0);
  assert(files.open("hard",true,h) == Status::invalid);
  assert(unlink(outside.at("hard").c_str()) == 0);
  assert(chmod(d.at("hard").c_str(),0644) == 0);
  assert(files.open("hard",false,h) == Status::invalid);
  assert(chmod(d.at("hard").c_str(),0600) == 0);
  assert(stage(files,"stage",{3}) == Status::ok);
  assert(files.publish("stage","link") == Status::invalid);
  assert(files.publish("stage","stage") == Status::invalid);
  assert(files.publish("stage","../escape") == Status::invalid);
  struct stat s{}; assert(stat(d.at("stage").c_str(),&s) == 0 && (s.st_mode&0777) == 0600);
  assert(files.open("busy.tmp",true,h) == Status::ok);
  assert(files.publish("busy.tmp","stage") == Status::conflict);
  assert(files.close(h,false) == Status::ok);
  int handles[16];
  for (int& x : handles) assert(files.open("stage",false,x) == Status::ok);
  assert(files.open("stage",false,h) == Status::full);
  for (int x : handles) assert(files.close(x,false) == Status::ok);
  size_t n=99; uint8_t byte;
  assert(files.read(handles[0],&byte,1,n) == Status::invalid && n==0);
  assert(files.close(handles[0],false) == Status::invalid);
  assert(files.write(-1,&byte,1) == Status::invalid);
}
void failures() {
  Directory d;
  const std::vector<uint8_t> old{1,2}, newer{3,4,5};
  for (const auto point : {Operation::open,Operation::write,Operation::fileSync,Operation::close,Operation::rename,Operation::directorySync}) {
    { PrivateFiles f(d.path.c_str()); assert(commit(f,old)); }
    {
      Fault fault; PrivateFiles f(d.path.c_str(),&fault); fault.arm(point,EIO);
      assert(!commit(f,newer));
      assert(readAll(f,"test.rec") == (point == Operation::directorySync ? newer : old));
      int h; assert(f.open("test.tmp",false,h) == Status::missing);
    }
    { PrivateFiles f(d.path.c_str()); assert(readAll(f,"test.rec") == (point == Operation::directorySync ? newer : old)); }
  }
  Fault fault; PrivateFiles f(d.path.c_str(),&fault);
  for (auto pair : {std::make_pair(ENOSPC,Status::full),std::make_pair(EDQUOT,Status::full),
      std::make_pair(EACCES,Status::readOnly),std::make_pair(EROFS,Status::readOnly),std::make_pair(ENODEV,Status::unavailable)}) {
    fault.arm(Operation::open,pair.first); int h;
    assert(f.open("missing",true,h) == pair.second);
    int w; assert(f.open("fault.tmp",true,w) == Status::ok);
    fault.arm(Operation::write,pair.first); uint8_t b=1;
    assert(f.write(w,&b,1) == pair.second); assert(f.close(w,false) == Status::ok); f.discard("fault.tmp");
  }
  fault.arm(Operation::write,EINTR); assert(stage(f,"retry.tmp",newer) == Status::ok);
  int h; assert(f.open("retry.tmp",false,h) == Status::ok);
  uint8_t buffer[16]; size_t n;
  fault.arm(Operation::read,EINTR); assert(f.read(h,buffer,sizeof(buffer),n) == Status::ok && n==3);
  fault.arm(Operation::read,EIO); assert(f.read(h,buffer,1,n) == Status::io && n==0);
  assert(f.close(h,false) == Status::ok);
  assert(f.open("retry.tmp",false,h) == Status::ok);
  records::detail::File shortRead(f); assert(shortRead.open("retry.tmp") == Status::ok);
  assert(shortRead.read(buffer,4) == Status::corrupt);
  assert(f.close(h,false) == Status::ok);
  fault.trace.clear(); assert(commit(f,newer));
  const auto& t=fault.trace;
  auto rename=std::find(t.begin(),t.end(),Operation::rename);
  assert(rename!=t.end() && *(rename-1)==Operation::close && *(rename-2)==Operation::fileSync);
  assert(rename+1!=t.end() && *(rename+1)==Operation::directorySync);
  assert(stage(f,"contacts.rec",{0xff}) == Status::ok);
  records::ContactStore corrupt(f); assert(corrupt.verify() == Status::corrupt);
}
void crashes() {
  Directory d;
  const std::vector<uint8_t> old{1,2}, newer{3,4,5};
  for (auto point : {Operation::open,Operation::write,Operation::fileSync,Operation::close,Operation::rename,Operation::directorySync}) {
    { PrivateFiles f(d.path.c_str()); assert(commit(f,old)); }
    const pid_t child=fork(); assert(child>=0);
    if (!child) {
      Fault fault; PrivateFiles f(d.path.c_str(),&fault);
      fault.crash=true; fault.arm(point,EIO); commit(f,newer); _exit(1);
    }
    int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==42);
    PrivateFiles f(d.path.c_str()); assert(f.ready()==Status::ok);
    assert(readAll(f,"test.rec") == (point==Operation::directorySync ? newer : old));
    // Abandoned uncommitted stage is never imported; next transaction replaces it.
    assert(commit(f,newer)); int h; assert(f.open("test.tmp",false,h)==Status::missing);
  }
}
void blobFixture() {
  Directory d;
  uint8_t buffer[8192]; size_t size=sizeof(buffer);
  assert(storage::read("missing",buffer,size)==storage::ReadResult::error);
  assert(!storage::write("missing",buffer,1));
  {
    Fault fault; PrivateFiles f(d.path.c_str(),&fault); assert(hoststorage::bindBlobFiles(&f));
    assert(!hoststorage::bindBlobFiles(&f));
    assert(storage::read("missing",buffer,size)==storage::ReadResult::missing);
    for (const char* key : {static_cast<const char*>(nullptr),"","../escape","bad.key","1234567890123456"})
      assert(!storage::write(key,buffer,1));
    contacts::Book book;
    assert(contacts::insert(book,"Ada Example","+12025550101")==contacts::ChangeResult::saved);
    settings::Values p; p.wifi=p.bluetooth=p.batterySaver=p.cellularMessages=true; assert(settings::save(p));
    messages::History history; messages::Message m;
    m.direction=messages::Direction::outgoing; m.status=messages::Status::uncertain;
    m.unixSeconds=1797256800; m.deliveryId=0x0102030405060708ULL;
    std::strcpy(m.address,"+12025550101"); std::strcpy(m.body,"Fixture SMS");
    assert(messages::append(history,m)==messages::ChangeResult::saved);
    for (const char* key : {contacts::storageKey,"preferences",messages::storageKey}) {
      size=sizeof(buffer); assert(storage::read(key,buffer,size)==storage::ReadResult::ok);
      std::cout<<key<<' '; for (size_t i=0;i<size;++i) std::printf("%02x",buffer[i]); std::cout<<'\n';
    }
    size=1; buffer[0]=0x5a;
    assert(storage::read(contacts::storageKey,buffer,size)==storage::ReadResult::error && size==1 && buffer[0]==0x5a);
    for (auto point : {Operation::open,Operation::write,Operation::fileSync,Operation::close,Operation::rename}) {
      fault.arm(point,EIO);
      assert(contacts::update(book,1,"Rejected","123")==contacts::ChangeResult::writeFailed);
      assert(std::strcmp(book.entries[0].name,"Ada Example")==0);
      int h; assert(f.open("contacts_v1.tmp",false,h)==Status::missing);
    }
    for (auto point : {Operation::read,Operation::close}) {
      fault.arm(point,EIO); size=sizeof(buffer); buffer[0]=0x5a;
      assert(storage::read(contacts::storageKey,buffer,size)==storage::ReadResult::error && size==sizeof(buffer) && buffer[0]==0x5a);
    }
    assert(storage::capacity().totalEntries==0);
    assert(hoststorage::bindBlobFiles(nullptr));
  }
  { PrivateFiles f(d.path.c_str()); assert(hoststorage::bindBlobFiles(&f));
    contacts::Book book; messages::History h; settings::Values p;
    assert(contacts::load(book)==contacts::LoadResult::ready && book.count==1);
    assert(messages::load(h)==messages::LoadResult::ready && h.count==1 && h.entries[0].status==messages::Status::uncertain);
    assert(settings::load(p)==settings::LoadResult::saved && p.wifi && p.cellularMessages);
    assert(stage(f,"contacts_v1.blob",{0xff})==Status::ok);
    assert(contacts::load(book)==contacts::LoadResult::error && book.count==1);
    assert(hoststorage::bindBlobFiles(nullptr));
  }
}
int main() { containment(); failures(); crashes(); blobFixture(); }
