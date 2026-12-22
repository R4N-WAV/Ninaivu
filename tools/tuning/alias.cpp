#include <ninaivu/tape.hpp>
#include <cstdio>
#include <cmath>
using namespace nnv;
int main(){ RecordVoice C{.65,.16,.08},H{.325,.16,.08}; const RecordVoice* vs[]={nullptr,&C,&H};
 for(auto*v:vs) for(double s:{.12,.5,1.}) for(int t=0;t<10;t++){ RecordChannel r; r.prepare(48000); r.setVoice(v);
  for(int n=0;n<96000;n++){ double x; auto w=[&](double f){return sin(2*M_PI*f*n/48000.);};
   if(t<8){double f[]={7000,9000,11000,15000}; x=pow(10,(t<4?-18:-6)/20.)*w(f[t%4]);} else if(t==8) x=.5*(.8*w(60)+.2*w(7000)); else x=.25*(w(18000)+w(19000));
   float y=r.tick(float(x),s); if(n>=48000) fwrite(&y,4,1,stdout);} } }
