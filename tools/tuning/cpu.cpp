// CPU per sample, new vs v0.1.0, same machine, interleaved; usage: bench seconds
#include <ninaivu/engine.hpp>
#include <chrono>
#include <vector>
#include <cstdio>
#include <algorithm>
#include <cmath>
using namespace nnv;
int main(int c,char**a){ double sec=atof(a[1]); const int B=64; for(int k=-1;k<5;k++){ 
#ifdef NEWSOUND
 Engine e(SoundMode::Updated);
#else
 Engine e;
#endif
 e.setParamNormalized(kProcessorOn,k>=0); e.setParamNormalized(kCartridge,std::max(k,0)/4.); e.setParamNormalized(kMix,1);e.setParamNormalized(kAmount,1);e.setParamNormalized(kFeedback,.5);e.setParamNormalized(kRoute,1);e.setParamNormalized(kSaturation,.5);
 e.prepare({48000,B}); std::vector<float> x(B),y(B),z(B); std::vector<double> t; double ph=0; int N=sec*48000/B;
 for(int i=0;i<N;i++){ for(auto&v:x)v=.3*sin(ph+=.03); auto q=std::chrono::steady_clock::now(); e.process(x.data(),x.data(),y.data(),z.data(),B,nullptr,0,{140,true,true}); t.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-q).count()); }
 std::sort(t.begin(),t.end()); printf("%d p50 %.1f%% p95 %.1f%% p99.9 %.1f%%\n",k,t[N/2]/13.333,t[N*95/100]/13.333,t[N*999/1000]/13.333);} }
