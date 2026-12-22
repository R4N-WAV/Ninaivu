// rend legacy|updated rate bpm in.f32(stereo) out.f32 [id=physical ...] [v.key=x ...]
#include <ninaivu/engine.hpp>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <cmath>
#include <algorithm>
using namespace nnv;
int main(int c,char**a){ Engine e(!strcmp(a[1],"legacy")?SoundMode::Legacy:SoundMode::Updated); double F=atof(a[2]),bpm=atof(a[3]); Voicing v; DiagnosticConfig dc;
 for(int i=6;i<c;i++){ std::string s=a[i]; auto q=s.find('='); std::string k=s.substr(0,q); double x=atof(s.c_str()+q+1);
  if(isdigit(k[0])){auto&d=desc(paramIndex(atoi(k.c_str()))); e.setParamNormalized(d.id,toNormalized(d,x));}
  else if(k=="curve")v.record.curve=x; else if(k=="load")v.record.loadSlope=x; else if(k=="mem")v.record.memSlope=x; else if(k=="lp")v.playbackLpHz=x; else if(k=="sep")v.separatedReturn=x; else if(k=="cap")v.resonanceCap=x; else if(k=="tau")v.resonanceRefMin=x; else if(k=="amt")v.amountCurve=x; else if(k=="gl")v.grainScatterLin=x; else if(k=="fd")v.foldDepthCurve=x; else if(k=="rl")v.rippleLagLin=x; else if(k=="re")v.rippleLagExp=x; else if(k[0]=='m'&&isdigit(k[1]))v.blendCorr[k[1]-'0']=x; else if(k[0]=='t'&&isdigit(k[1]))v.trim[k[1]-'0']=x; else if(k=="drift")dc.driftScale=x; else {fprintf(stderr,"? %s\n",k.c_str());return 2;} }
 e.setVoicing(v); e.setDiagnostics(dc); if(!e.prepare({F,256}))return 1;
 FILE*f=fopen(a[4],"rb"); fseek(f,0,SEEK_END); size_t n=ftell(f)/8; rewind(f); std::vector<float> x(n*2),L(n),R(n),o(n),p(n); fread(x.data(),8,n,f); fclose(f);
 for(size_t i=0;i<n;i++){L[i]=x[2*i];R[i]=x[2*i+1];}
 for(size_t i=0;i<n;i+=256){int m=std::min<size_t>(256,n-i); e.process(&L[i],&R[i],&o[i],&p[i],m,nullptr,0,{bpm,true,true});}
 for(size_t i=0;i<n;i++){x[2*i]=o[i];x[2*i+1]=p[i];} f=fopen(a[5],"wb"); fwrite(x.data(),8,n,f); fclose(f);
 auto&d=e.diagnostics(); fprintf(stderr,"{\"fbknee\":%llu,\"wetknee\":%llu,\"minE\":%g,\"quar\":%llu,\"tail\":%llu,\"tape\":%g}\n",(unsigned long long)d.feedbackKnee,(unsigned long long)d.emergencyWetKnee,d.minEnergyFactor,(unsigned long long)d.quarantines,(unsigned long long)d.tailTerminations,d.maxTapeAbs);}
