#include "../KozmosUpdater/kz_core.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <openssl/sha.h>
static std::vector<uint8_t> rd(const char* p){ std::ifstream f(p,std::ios::binary); return {std::istreambuf_iterator<char>(f),{}}; }
static std::string sh(const std::vector<uint8_t>& v){ unsigned char o[32]; SHA256(v.data(),v.size(),o); char b[65]; for(int i=0;i<32;i++) sprintf(b+2*i,"%02x",o[i]); return b; }
int main(int argc,char**argv){
  int fails=0;
  auto expect=[&](bool c,const char*m){ printf("%s %s\n",c?"OK  ":"FAIL",m); if(!c) fails++; };
  expect(verCmp("0.7.3","0.7.1")>0,"0.7.3 > 0.7.1");
  expect(verCmp("v0.7.10","0.7.9")>0,"0.7.10 > 0.7.9");
  expect(verCmp("0.8.0","0.7.99")>0,"0.8.0 > 0.7.99");
  expect(verCmp("0.7.3","v0.7.3")==0,"v-prefix esit");
  expect(normVer(" v0.7.3\r")=="0.7.3","normVer");
  expect(validVer("0.7.3") && !validVer("") && !validVer("abc") && !validVer("0.7.3;rm"),"validVer");
  std::vector<TrPair> tr(std::begin(kDefaultTr),std::end(kDefaultTr));
  struct { const char* in; const char* want; } cases[]={{argv[1],argv[2]},{argv[3],argv[4]}};
  for(auto& cs:cases){
    auto raw=rd(cs.in); TrReport r; std::string err;
    bool ok=trPatch(raw,tr,r,err);
    printf("  %s -> %d yer, %d/%d etiket, atlanan %zu\n",cs.in,r.occ,r.ok,r.total,r.skipped.size());
    expect(ok && sh(raw)==cs.want, "trPatch Python ile bayt bayt ayni");
  }
  expect(jsonStr("{\n  \"orig_sha256\": \"abc\",\n  \"patched_sha256\": \"def\"}","patched_sha256")=="def","jsonStr");
  auto L=lines("a\r\nb\n\nc"); expect(L.size()==4 && L[0]=="a" && L[3]=="c","lines");
  printf(fails?"\n%d HATA\n":"\nTUM TESTLER GECTI\n",fails); return fails?1:0;
}
