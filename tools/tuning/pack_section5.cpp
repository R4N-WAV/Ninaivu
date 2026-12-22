#include <ninaivu/engine.hpp>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>
#include <cstring>
#include <cstdlib>
using namespace nnv;
int main(int argc,char**argv){ Voicing v; bool alt=false; int only=-2; double dec=-1;
 for(int i=1;i<argc;i++){ std::string a=argv[i]; auto e=a.find('='); std::string k=a.substr(0,e); double x=e==std::string::npos?0:atof(a.c_str()+e+1);
  if(k=="alt")alt=true; if(k=="curve")v.record.curve=x; if(k=="load")v.record.loadSlope=x; if(k=="mem")v.record.memSlope=x; if(k=="sep")v.separatedReturn=x; if(k=="cap")v.resonanceCap=x; if(k=="tau")v.resonanceRefMin=x; if(k=="amt")v.amountCurve=x;
  if(k[0]=='t'&&isdigit(k[1]))v.trim[k[1]-'0']=x; if(k=="gl")v.grainScatterLin=x; if(k=="fd")v.foldDepthCurve=x; if(k=="dec")dec=x; if(k=="rl")v.rippleLagLin=x; if(k=="re")v.rippleLagExp=x;}
 for(int c=-1;c<5;c++) for(int a:{35,70,100}) for(int r:{0,1}) for(int fb:{0,40}){ Engine e(SoundMode::Updated); e.setVoicing(v);
  auto set=[&](uint32_t id,double x){e.setParamNormalized(id,toNormalized(desc(paramIndex(id)),x));};
  set(kProcessorOn,c>=0);set(kCartridge,std::max(c,0));set(kAmount,a);set(kRoute,r);set(kFeedback,fb);set(kDivisionL,10);set(kMix,100); if(dec>0)set(kResDecay,dec);
  if(!e.prepare({48000,256}))return 1; std::vector<float> x(96000),y(96000),z(96000);
  for(int n=0;n<7680;n++){auto w=[&](int f){return sin(2*3.141592653589793*(alt?(f==220?247:f==660?741:1976):f)*n/48000);}; x[n]=.11*(w(220)+.5*w(660)+.25*w(1760))*std::min(1.,std::min(n,7680-n)/240.);}
  for(int n=0;n<96000;n+=256)e.process(&x[n],&x[n],&y[n],&z[n],256,nullptr,0,{120,true,false}); fwrite(y.data(),4,y.size(),stdout);}}
