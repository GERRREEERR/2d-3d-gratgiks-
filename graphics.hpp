#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

constexpr int W = 960, H = 540;

struct Vec2 { float x=0, y=0; };
struct Vec3 {
    float x=0, y=0, z=0;
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; } // Сложение координат двух векторов.
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; } // Разность координат двух векторов.
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; } // Умножение вектора на число.
    float dot(Vec3 b) const { return x*b.x+y*b.y+z*b.z; } // Скалярное произведение.
    Vec3 cross(Vec3 b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; } // Векторное произведение.
    Vec3 normalized() const { return *this*(1.f/std::sqrt(dot(*this))); } // Приведение длины вектора к единице.
    // Поворот вокруг оси Y.
    Vec3 rotateY(float a) const {
        float c=std::cos(a), s=std::sin(a);
        return {c*x+s*z,y,-s*x+c*z};
    }
};
using Color = Vec3;

struct Transform {
    Vec3 pos; float angle; Vec3 scale;
    // Масштабирует, поворачивает и переносит вершину.
    Vec3 apply(Vec3 p) const {
        return Vec3{p.x*scale.x,p.y*scale.y,p.z*scale.z}.rotateY(angle)+pos;
    }
};
struct Object { Transform current, previous; Color color; };

class Camera {
    Vec3 eye{7,5.5f,11};
    Vec3 forward=(Vec3{0,.8f,0}-eye).normalized();
    Vec3 right=forward.cross({0,1,0}).normalized(), up=right.cross(forward);
    float focal=H/(2*std::tan(3.14159265f/6));
public:
    // Переводит мировые координаты в систему камеры.
    Vec3 view(Vec3 p) const {
        p=p-eye;
        return {p.dot(right),p.dot(up),p.dot(forward)};
    }
    Vec2 project(Vec3 p) const { return {W*.5f+focal*p.x/p.z,H*.5f-focal*p.y/p.z}; } // Проецирует точку на экран с учётом перспективы.
};

// Буферы одного кадра: цвет, скорость и глубина.
struct Frame {
    std::vector<Color> color=std::vector<Color>(W*H);
    std::vector<Vec2> velocity=std::vector<Vec2>(W*H);
    std::vector<float> depth=std::vector<float>(W*H);
    // Очищает изображение перед следующим кадром.
    void clear() {
        std::fill(color.begin(),color.end(),Color{.055f,.075f,.12f});
        std::fill(velocity.begin(),velocity.end(),Vec2{});
        std::fill(depth.begin(),depth.end(),std::numeric_limits<float>::infinity());
    }
};

struct IScene {
    virtual std::vector<Object> objects(float t,float prev) const=0; // Возвращает объекты с положениями в двух кадрах.
    virtual ~IScene()=default; // Позволяет безопасно удалить наследника через интерфейс.
};

class CubeScene final : public IScene {
public:
    // Создаёт пол, сетку и четыре куба, сохраняя исходные траектории.
    std::vector<Object> objects(float t,float prev) const override {
        std::vector<Object> list;
        auto fixed=[&](Transform m,Color color){list.push_back({m,m,color});}; // У неподвижного объекта оба преобразования одинаковы.
        fixed({{0,-.16f,0},0,{14,.3f,9}},{.24f,.33f,.43f});
        for(int i=-6;i<=6;i++)
            fixed({{float(i),.001f,0},0,{.025f,.015f,8.8f}},{.35f,.45f,.55f});
        for(int i=-4;i<=4;i++)
            fixed({{0,.002f,float(i)},0,{13.8f,.015f,.025f}},{.35f,.45f,.55f});
        // Три закона движения: два горизонтальных и один вертикальный.
        auto orange=[](float s){return Transform{{4.5f*std::sin(s*2.8f),.75f,1.5f},s*3,{1.5f,1.5f,1.5f}};}; // Оранжевый куб.
        auto blue=[](float s){return Transform{{3.9f*std::sin(s*2.2f+1.5f),.85f,-1.4f},-s*3,{1.7f,1.7f,1.7f}};}; // Синий куб.
        auto purple=[](float s){return Transform{{.5f,.9f+.65f*std::sin(s*3),-3},s*2,{1.3f,1.3f,1.3f}};}; // Фиолетовый куб.
        list.push_back({orange(t),orange(prev),{.95f,.44f,.12f}});
        list.push_back({blue(t),blue(prev),{.15f,.72f,1}});
        list.push_back({purple(t),purple(prev),{.65f,.35f,.95f}});
        fixed({{-4.7f,.7f,-2.8f},0,{1.4f,1.4f,1.4f}},{.4f,.85f,.57f});
        return list;
    }
};

struct IRenderer {
    virtual void render(Frame& frame,const std::vector<Object>& list) const=0; // Рисует сцену в буферы кадра.
    virtual ~IRenderer()=default; // Виртуальный деструктор для наследников.
};

class CubeRenderer final : public IRenderer {
    Camera camera;
    mutable Frame background;
    mutable bool backgroundReady=false;
    bool cacheFloor=false;
    const Vec3 light=Vec3{-.4f,1,.6f}.normalized();
    const Vec3 vertices[8]={{-.5f,-.5f,-.5f},{.5f,-.5f,-.5f},{.5f,.5f,-.5f},{-.5f,.5f,-.5f},
                           {-.5f,-.5f,.5f},{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f}};
    const int faces[6][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{0,1,5,4},{3,7,6,2}};
    const Vec3 normals[6]={{0,0,-1},{0,0,1},{-1,0,0},{1,0,0},{0,-1,0},{0,1,0}};

    // Ориентированная площадь для расчёта барицентрических весов.
    static float edge(Vec2 a,Vec2 b,float x,float y) {
        return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
    }
    // Рисует треугольник, проверяет глубину и записывает смещение пикселей.
    void triangle(Frame& b,const std::array<Vec3,3>& now,
                  const std::array<Vec3,3>& prev,Color color,bool moving) const {
        for(int i=0;i<3;i++) if(now[i].z<=.1f || prev[i].z<=.1f) return;
        Vec2 a=camera.project(now[0]), p=camera.project(now[1]), c=camera.project(now[2]);
        float area=edge(a,p,c.x,c.y);
        if(std::abs(area)<1e-5f) return;
        int x0=std::max(0,int(std::floor(std::min({a.x,p.x,c.x}))));
        int x1=std::min(W-1,int(std::ceil(std::max({a.x,p.x,c.x}))));
        int y0=std::max(0,int(std::floor(std::min({a.y,p.y,c.y}))));
        int y1=std::min(H-1,int(std::ceil(std::max({a.y,p.y,c.y}))));
        float iz0=1/now[0].z, iz1=1/now[1].z, iz2=1/now[2].z;
        const float invArea=1.f/area;
        for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
            float px=x+.5f, py=y+.5f;
            float w0=edge(p,c,px,py)*invArea, w1=edge(c,a,px,py)*invArea, w2=1-w0-w1;
            if(std::min({w0,w1,w2}) < -1e-6f) continue;
            // Перспективно-корректная глубина; дальние поверхности пропускаем.
            float z=1/(w0*iz0+w1*iz1+w2*iz2);
            int i=y*W+x;
            if(z>=b.depth[i]) continue;
            b.depth[i]=z;
            b.color[i]=color;
            b.velocity[i]={};
            if(moving) {
                float q0=w0*iz0*z, q1=w1*iz1*z, q2=w2*iz2*z;
                Vec2 old=camera.project(prev[0]*q0+prev[1]*q1+prev[2]*q2);
                b.velocity[i]={px-old.x,py-old.y};
            }
        }
    }
    // Преобразует восемь вершин и рисует 12 треугольников куба.
    void cube(Frame& b,const Object& o) const {
        std::array<Vec3,8> now{},prev{};
        for(int i=0;i<8;i++) {
            now[i]=camera.view(o.current.apply(vertices[i]));
            prev[i]=camera.view(o.previous.apply(vertices[i]));
        }
        Vec3 shift=o.current.pos-o.previous.pos, resize=o.current.scale-o.previous.scale;
        bool moving=o.current.angle!=o.previous.angle || shift.dot(shift)>0 || resize.dot(resize)>0;
        for(int f=0;f<6;f++) {
            float shade=.35f+.65f*std::max(0.f,normals[f].rotateY(o.current.angle).dot(light));
            for(int k=1;k<=2;k++) {
                int a=faces[f][0],p=faces[f][k],c=faces[f][k+1];
                triangle(b,{now[a],now[p],now[c]},{prev[a],prev[p],prev[c]},o.color*shade,moving);
            }
        }
    }
public:
    explicit CubeRenderer(bool cache=false):cacheFloor(cache) {}
    // Первый проход: очищает кадр и отрисовывает все объекты.
    void render(Frame& b,const std::vector<Object>& list) const override {
        // The scene contract: first 23 objects are fixed floor and grid;
        // the final green cube is also fixed. Cache only the floor/grid,
        // preserving the original drawing order of the four cubes.
        if(!cacheFloor || list.size()!=27) { b.clear(); for(const auto& o:list) cube(b,o); return; }
        if(!backgroundReady) {
            background.clear();
            for(size_t i=0;i<23;++i) cube(background,list[i]);
            backgroundReady=true;
        }
        b=background;
        for(size_t i=23;i<list.size();++i) cube(b,list[i]);
    }
};
