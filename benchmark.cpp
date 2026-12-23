#include "effects.hpp"
#include <chrono>
#include <iostream>
int main(){CubeScene s; CubeRenderer r; Pipeline p(s,r); MotionBlur a; ReferenceMotionBlur b; p.draw(.15f,.15f-1.f/60); p.process(b,1.f/60,.06f);auto ref=p.pixels();p.process(a,1.f/60,.06f);int diff=0,maxd=0;for(size_t i=0;i<ref.size();i++){auto q=p.pixels()[i];if(q!=ref[i])diff++;for(int k=0;k<24;k+=8)maxd=std::max(maxd,std::abs(int((q>>k)&255)-int((ref[i]>>k)&255)));}std::cout<<"different="<<diff<<" max channel="<<maxd<<'\n';for(auto e:{static_cast<IPixelEffect*>(&b),static_cast<IPixelEffect*>(&a)}){auto t=std::chrono::steady_clock::now();for(int i=0;i<100;i++)p.process(*e,1.f/60,.06f);std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()/100<<" ms\n";}}
