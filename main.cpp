// Motion Blur, C++17. Здесь собираются классы программы.
#include "effects.hpp"
#include "window.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <chrono>

// Записывает кадр в файл PPM (для проверки без графического окна).
void savePPM(const Pipeline& p,const std::string& path) {
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<W<<" "<<H<<"\n255\n";
    for(auto pixel:p.pixels()) {
        char rgb[3]={char(pixel>>16),char(pixel>>8),char(pixel)};
        out.write(rgb,3);
    }
    if(!out) throw std::runtime_error("Cannot write image");
}

// Проверяет движение, неподвижные пиксели, нулевую выдержку и паузу.
int runTest(Pipeline& p,const IPixelEffect& raw,const IPixelEffect& blur) {
    p.draw(.15f,.15f-1.f/60);
    p.process(raw,1.f/60,.06f);auto original=p.pixels();
    p.process(blur,1.f/60,.06f);
    int changed=0,stationary=0;
    for(int i=0;i<W*H;i++) if(original[i]!=p.pixels()[i]) {
        ++changed;
        Vec2 v=p.buffers().velocity[i];
        if(v.x==0 && v.y==0) ++stationary;
    }
    p.process(blur,1.f/60,0);bool zero=p.pixels()==original;
    p.draw(.15f,.15f);
    p.process(raw,1.f/60,.06f);original=p.pixels();
    p.process(blur,1.f/60,.06f);bool paused=p.pixels()==original;
    std::cout<<"Changed pixels: "<<changed<<"\nStationary pixels changed: "<<stationary
             <<"\nZero exposure: "<<zero<<"\nPause: "<<paused<<'\n';
    return changed>0 && stationary==0 && zero && paused?0:1;
}

// Создаёт объекты и запускает окно, тест или сохранение кадра.
int main(int argc,char** argv) {
    try {
        CubeScene scene;CubeRenderer renderer(true);Pipeline pipeline(scene,renderer);
        RawEffect raw;MotionBlur blur;VelocityEffect velocity;CompareEffect compare(raw,blur);
        std::array<const IPixelEffect*,4> effects={&blur,&raw,&velocity,&compare};
        if(argc>1 && std::string(argv[1])=="--bench") {
            using Clock=std::chrono::steady_clock;
            double draw=0, effect=0;
            for(int i=0;i<101;++i) {
                auto a=Clock::now(); pipeline.draw(i/60.f,(i-1)/60.f);
                auto b=Clock::now(); pipeline.process(blur,1.f/60,.06f); auto c=Clock::now();
                if(i) { draw+=std::chrono::duration<double,std::milli>(b-a).count(); effect+=std::chrono::duration<double,std::milli>(c-b).count(); }
            }
            std::cout<<"Draw ms: "<<draw/100<<" Blur+pack ms: "<<effect/100<<"\n"; return 0;
        }
        if(argc>1 && std::string(argv[1])=="--test") return runTest(pipeline,raw,blur);
        if(argc>1 && std::string(argv[1])=="--snapshot") {
            std::string mode=argc>2?argv[2]:"compare";
            int i=mode=="blur"?0:mode=="raw"?1:mode=="velocity"?2:3;
            pipeline.draw(.15f,.15f-1.f/60);
            pipeline.process(*effects[i],1.f/60,.06f);
            savePPM(pipeline,argc>3?argv[3]:"motion_blur.ppm");return 0;
        }
#ifdef _WIN32
        Window window(pipeline,effects);return window.run();
#else
        std::cout<<"Use --test or --snapshot on Linux.\n";return 0;
#endif
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
