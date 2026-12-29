// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/cube_renderer.h"
#include "engines/boggle/classic/layout.h"
#include "engines/boggle/classic/game.h"
#include "engines/boggle/classic/highscores.h"
#include "tests/engines/boggle/fixtures.h"
#include "tests/engines/boggle/system.h"
#include "tests/support/test.h"
#include <algorithm>
#include <numeric>
using namespace reluva;
using namespace reluva::boggle;
namespace {
CubeGeometry geometry() {
    Mesh mesh;CHECK(!readMesh(fixtures::cubeMesh(),mesh));for(auto& material:mesh.materials)material.specular={};
    CubeGeometry g;CHECK(!g.prepare(mesh,1));return g;
}
image::Image atlas(uint8_t r,uint8_t g,uint8_t b) {
    image::Image image;image.w=image.h=512;image.rgba.resize(512*512*4);
    for(size_t i=0;i<image.rgba.size();i+=4){image.rgba[i]=r;image.rgba[i+1]=g;image.rgba[i+2]=b;image.rgba[i+3]=255;}
    return image;
}
image::Image coordinateAtlas(bool qu=false) {
    auto image=atlas(0,0,qu?19:17);
    for(int y=0;y<512;++y)for(int x=0;x<512;++x) {
        auto* p=image.rgba.data()+(y*512+x)*4;
        p[0]=uint8_t(qu?255-x%256:x%256);p[1]=uint8_t(qu?255-y%256:y%256);
    }
    return image;
}
void fractionalTextureCoordinates() {
    const auto letters=coordinateAtlas(),qu=coordinateAtlas(true);
    // At depth eight the projected cap and its centre have exact integer
    // displacements. Both 0/1 and 0.1/0.9 UVs meet at exactly 0.5 in Q16.
    CameraParameters parameters;parameters.position={0,0,-8.5};const CameraProjection camera(parameters);
    for(bool master:{false,true})for(bool rounded:{false,true})for(bool inset:{false,true}) {
        auto coarse=geometry();if(rounded)coarse.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        for(auto& material:coarse.mesh.materials)material.diffuse={1,1,1,1};
        if(inset)for(auto& uv:coarse.mesh.texcoords)for(auto& value:uv)value=.1+.8*value;
        auto refined=coarse;auto& mesh=refined.mesh;const auto face=mesh.faces[2];const auto material=mesh.faceMaterials[2];
        const auto normal=mesh.normalFaces[2][0],centre=uint32_t(mesh.positions.size());
        mesh.positions.push_back({0,.5,0});mesh.texcoords.push_back({.5,.5});
        mesh.faces[2]={face[0],face[1],centre};mesh.normalFaces[2]={normal,normal,normal};
        for(size_t k=1;k<4;++k){mesh.faces.push_back({face[k],face[(k+1)%4],centre});mesh.normalFaces.push_back({normal,normal,normal});mesh.faceMaterials.push_back(material);}
        CubeRenderer a,b;CHECK(!a.prepare(coarse) && !b.prepare(refined));const size_t side=master?5:4;
        for(unsigned pattern=0;pattern<4;++pattern)for(bool gouraud:{false,true}) {
            std::vector<std::string> faces(side*side);
            for(size_t i=0;i<faces.size();++i) {
                const auto index=(i+(pattern==3?16:0))%27;
                faces[i]=pattern<2?(pattern==0?"A":"QU"):(index==26?"QU":std::string(1,char('A'+index)));
            }
            Board board;CHECK(!board.set(side,faces));
            Surface expected,actual;expected.create(800,600,PixelFormat::RGBA32);actual=expected;
            a.draw(expected,board,camera,letters,qu,{},0,true,false,gouraud);b.draw(actual,board,camera,letters,qu,{},0,true,false,gouraud);
            for(size_t cell=0;cell<side*side;++cell) {
                const auto p=a.cellCenter(camera,cell,side),q=b.cellCenter(camera,cell,side);CHECK(p.x==q.x && p.y==q.y);
                const auto* x=expected.row(p.y)+p.x*4;const auto* y=actual.row(q.y)+q.x*4;
                CHECK(std::equal(x,x+4,y));
                const auto& word=faces[cell];const int index=word[0]-'A';
                const int u=((index%5)*2+1)*512/12,v=((index/5)*2+1)*512/12;
                CHECK(x[0]==(word=="QU"?255-u%256:u%256) && x[1]==(word=="QU"?255-v%256:v%256) && x[2]==(word=="QU"?19:17));
                CHECK(a.cellAt(camera,p.x,p.y,side)==cell && b.cellAt(camera,p.x,p.y,side)==cell);
            }
        }
    }
}
void atlasEndpoints() {
    const auto letters=coordinateAtlas(),qu=coordinateAtlas(true);
    CameraParameters parameters;parameters.position={0,0,-8.5};const CameraProjection camera(parameters);
    for(bool master:{false,true})for(bool rounded:{false,true})for(int u:{0,1})for(int v:{0,1}) {
        auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        for(auto& material:g.mesh.materials)material.diffuse={1,1,1,1};
        // Constant coordinates isolate endpoint addressing from interpolation.
        for(auto& uv:g.mesh.texcoords)uv={double(u),double(v)};
        CubeRenderer renderer;CHECK(!renderer.prepare(g));const size_t side=master?5:4;
        const std::array<std::string,4> words={"A","E","Z","QU"};std::vector<std::string> faces(side*side);
        for(size_t i=0;i<faces.size();++i)faces[i]=words[i%words.size()];
        Board board;CHECK(!board.set(side,faces));
        for(bool gouraud:{false,true}) {
            Surface screen;screen.create(800,600,PixelFormat::RGBA32);renderer.draw(screen,board,camera,letters,qu,{},0,true,false,gouraud);
            for(size_t cell=0;cell<faces.size();++cell) {
                const auto p=renderer.cellCenter(camera,cell,side);const auto* pixel=screen.row(p.y)+p.x*4;
                const auto& word=faces[cell];const int index=word[0]-'A';
                const int x=std::min(511,(index%5+(rounded?1-u:u))*512/6),y=std::min(511,(index/5+1-v)*512/6);
                CHECK(pixel[0]==(word=="QU"?255-x%256:x%256) && pixel[1]==(word=="QU"?255-y%256:y%256) && pixel[2]==(word=="QU"?19:17) && pixel[3]==255);
                CHECK(renderer.cellAt(camera,p.x,p.y,side)==cell);
            }
        }
    }
}
void sharedEdges() {
    const auto white=atlas(255,255,255);
    CameraParameters parameters;parameters.position={0,0,-10};const CameraProjection camera(parameters);
    for(bool master:{false,true})for(bool rounded:{false,true})for(bool insideOut:{false,true}) {
        auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        auto& mesh=g.mesh;
        // Moving the independent cap vertices inward exposes the reverse-wound
        // cap. This invented shape checks the renderer's existing two-sided path.
        if(insideOut)for(size_t face:{2u,3u})for(auto vertex:mesh.faces[face])mesh.positions[vertex][1]*=-1;
        const auto first=uint32_t(mesh.normals.size());mesh.normals.push_back({.6,.8,0});mesh.normals.push_back({-.6,.8,0});
        const auto faces=mesh.faces,normalFaces=mesh.normalFaces;const auto materials=mesh.faceMaterials;
        mesh.faces.clear();mesh.normalFaces.clear();mesh.faceMaterials.clear();
        for(size_t f=0;f<faces.size();++f) {
            if(f==2 || f==3) {
                const auto& v=faces[f];mesh.faces.push_back({v[0],v[1],v[2]});mesh.faces.push_back({v[0],v[2],v[3]});
                mesh.normalFaces.push_back({first,first,first});mesh.normalFaces.push_back({first+1,first+1,first+1});
                mesh.faceMaterials.push_back(materials[f]);mesh.faceMaterials.push_back(materials[f]);
            } else {mesh.faces.push_back(faces[f]);mesh.normalFaces.push_back(normalFaces[f]);mesh.faceMaterials.push_back(materials[f]);}
        }
        auto reversed=g;
        // Reorder only the two adjacent triangles of each cap. Other faces
        // retain their order, isolating edge ownership from overlapping surfaces.
        for(size_t face:{2u,4u}) {
            std::swap(reversed.mesh.faces[face],reversed.mesh.faces[face+1]);
            std::swap(reversed.mesh.normalFaces[face],reversed.mesh.normalFaces[face+1]);
            std::swap(reversed.mesh.faceMaterials[face],reversed.mesh.faceMaterials[face+1]);
        }
        CubeRenderer a,b;CHECK(!a.prepare(g) && !b.prepare(reversed));const size_t side=master?5:4;
        Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        for(bool gouraud:{false,true}) {
            Surface expected,actual;expected.create(800,600,PixelFormat::RGBA32);actual=expected;
            a.draw(expected,board,camera,white,white,{},0,true,true,gouraud);b.draw(actual,board,camera,white,white,{},0,true,true,gouraud);
            CHECK(expected.pixels==actual.pixels);
            for(size_t cell=0;cell<side*side;++cell){const auto p=a.cellCenter(camera,cell,side);CHECK(a.cellAt(camera,p.x,p.y,side)==cell && b.cellAt(camera,p.x,p.y,side)==cell);}
            const int x=(1-int(side))*55000,y=(int(side)-1)*55000;
            const auto lo=camera.project(x-40000,y+40000,-50000,100000,5,4),hi=camera.project(x+40000,y-40000,-50000,100000,5,4);
            for(int py=lo.y;py<=hi.y;++py)for(int px=lo.x;px<=hi.x;++px)CHECK(actual.row(py)[px*4+3]==255); // no internal seam holes
            const auto start=camera.project(x-50000,y-50000,-50000,100000,5,4),end=camera.project(x+50000,y+50000,-50000,100000,5,4);
            const int dx=end.x-start.x,dy=end.y-start.y,steps=std::gcd(std::abs(dx),std::abs(dy));
            CHECK(steps>1);
            for(int step=1;step<steps;++step) {
                const int px=start.x+dx/steps*step,py=start.y+dy/steps*step;
                CHECK(actual.row(py)[px*4+3]==255 && a.cellAt(camera,px,py,side)==0 && b.cellAt(camera,px,py,side)==0);
            }
        }
    }
}
void topology() {
    auto g=geometry();CubeRenderer renderer;CHECK(!renderer.prepare(g) && renderer.active() && renderer.triangleCount()==12);
    auto polygon=[&](const std::vector<std::array<double,3>>& points) {
        auto next=g;const size_t first=next.mesh.positions.size();next.mesh.faces[2].clear();next.mesh.normalFaces[2].clear();
        for(size_t i=0;i<points.size();++i){next.mesh.positions.push_back(points[i]);next.mesh.texcoords.push_back({.5,.5});next.mesh.faces[2].push_back(uint32_t(first+i));next.mesh.normalFaces[2].push_back(2);}
        return next;
    };
    auto concave=polygon({{-.5,.5,-.5},{-.5,.5,.5},{.5,.5,.5},{0,.5,0},{.5,.5,-.5}});
    CHECK(!renderer.prepare(concave) && renderer.triangleCount()==13);
    auto collinear=polygon({{-.5,.5,-.5},{-.5,.5,0},{-.5,.5,.5},{.5,.5,.5},{.5,.5,-.5}});
    CHECK(!renderer.prepare(collinear) && renderer.triangleCount()>=12 && renderer.triangleCount()<=13);
    auto folded=g;folded.mesh.positions[folded.mesh.faces[0][0]][0]+=.05;
    CHECK(!renderer.prepare(folded) && renderer.triangleCount()==12);
    auto crossed=polygon({{-.5,.5,-.5},{-.5,.5,.5},{.5,.5,-.5},{.5,.5,.5},{0,.5,.25}});
    CHECK(bool(renderer.prepare(crossed)) && !renderer.active());
    auto invalid=g;invalid.mesh.faces[0][0]=999;CHECK(bool(renderer.prepare(invalid)) && !renderer.active());
    CHECK(!renderer.prepare(g));CHECK(bool(renderer.prepare({})) && !renderer.active());
}
void raster() {
    auto g=geometry();CubeRenderer renderer;CHECK(!renderer.prepare(g));
    auto letters=atlas(200,100,50),qu=atlas(40,200,80);
    auto reversed=g;std::reverse(reversed.mesh.faces.begin(),reversed.mesh.faces.end());
    std::reverse(reversed.mesh.normalFaces.begin(),reversed.mesh.normalFaces.end());std::reverse(reversed.mesh.faceMaterials.begin(),reversed.mesh.faceMaterials.end());
    CubeRenderer backwards;CHECK(!backwards.prepare(reversed));
    for(bool master:{false,true}) {
        const size_t side=master?5:4;CameraProjection camera(classicLidView(master,43).camera);
        Board board;auto faces=std::vector<std::string>(side*side,"A");faces.back()="QU";CHECK(!board.set(side,faces));
        Surface screen,other;screen.create(800,600,PixelFormat::RGBA32);other=screen;
        renderer.draw(screen,board,camera,letters,qu,{},1,true);backwards.draw(other,board,camera,letters,qu,{},1,true);
        for(size_t i=0;i<side*side;++i) {
            const auto p=renderer.cellCenter(camera,i,side);CHECK(renderer.cellAt(camera,p.x,p.y,side)==i);
            const auto* a=screen.row(p.y)+p.x*4;const auto* b=other.row(p.y)+p.x*4;
            CHECK(std::equal(a,a+4,b)); // hidden back/bottom faces never overwrite the upward face
            CHECK(a[0]==(i+1==side*side?38:192) && a[1]==(i+1==side*side?167:83) && a[2]==(i+1==side*side?57:36) && a[3]==255);
        }
        CHECK(!renderer.cellAt(camera,0,0,side) && !renderer.cellAt(camera,799,599,side));
        CHECK(!renderer.cellAt(camera,-1,100,side) && !renderer.cellAt(camera,800,100,side));
        CHECK(!renderer.cellAt(camera,100,100,0));CHECK(renderer.cellCenter(camera,99,side).x==-1);
        const auto before=screen.pixels;renderer.draw(screen,board,camera,letters,qu,{0},1,true);CHECK(screen.pixels!=before);
        const auto selected=renderer.cellCenter(camera,0,side);CHECK(renderer.cellAt(camera,selected.x,selected.y,side)==0);
        CameraParameters near;near.position={0,0,0};Surface hidden;hidden.create(800,600,PixelFormat::RGBA32);const auto empty=hidden.pixels;
        renderer.draw(hidden,board,CameraProjection(near),letters,qu,{},1,true);CHECK(hidden.pixels==empty);
        auto bad=letters;bad.rgba.clear();renderer.draw(hidden,board,camera,bad,qu,{},1,true);CHECK(hidden.pixels==empty);
        Surface small;small.create(32,32,PixelFormat::RGBA32);renderer.draw(small,board,camera,letters,qu,{},1,true);
        CameraParameters extreme;extreme.position={0,0,-1.5};extreme.fov=10;
        renderer.draw(small,board,CameraProjection(extreme),letters,qu,{},1,false); // bounded near-plane intermediates under UBSan
    }
    Board board;CHECK(!board.set(4,std::vector<std::string>(16,"A")));
    for(int y=0;y<512;++y)for(int x=0;x<512;++x){auto* p=letters.rgba.data()+(y*512+x)*4;p[0]=uint8_t(x/2);p[1]=uint8_t(y/2);p[2]=0;}
    Surface a,b;a.create(800,600,PixelFormat::RGBA32);b=a;CameraProjection camera(classicLidView(false,43).camera);
    renderer.draw(a,board,camera,letters,qu,{},0x1997,true);renderer.draw(b,board,camera,letters,qu,{},0x1997,false);CHECK(a.pixels!=b.pixels);
    a=b;renderer.draw(b,board,camera,letters,qu,{},0x1997,false);CHECK(a.pixels==b.pixels);
}
void selectionMaterial() {
    for(bool rounded:{false,true})for(bool master:{false,true}) {
        auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        // Two opposite invented shoulder triangles form a non-letter group.
        auto& mesh=g.mesh;const uint32_t first=uint32_t(mesh.positions.size());
        for(double y:{.55,-.55})for(auto point:{std::array<double,3>{-.3,y,-.3},{.3,y,-.3},{0,y,.3}}){mesh.positions.push_back(point);mesh.texcoords.push_back({.5,.5});}
        const auto body=uint32_t(mesh.materials.size());MeshMaterial material;material.diffuse={.4,.5,.6,1};material.emissive={.05,0,.1};mesh.materials.push_back(material);
        mesh.faces.push_back({first,first+2,first+1});mesh.normalFaces.push_back({2,2,2});mesh.faceMaterials.push_back(body);
        mesh.faces.push_back({first+3,first+4,first+5});mesh.normalFaces.push_back({3,3,3});mesh.faceMaterials.push_back(body);
        CubeRenderer renderer;CHECK(!renderer.prepare(g));const size_t side=master?5:4;
        Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        auto letters=atlas(255,255,255);Surface normal,selected,again;normal.create(800,600,PixelFormat::RGBA32);selected=again=normal;
        CameraProjection camera(classicLidView(master,43).camera);
        renderer.draw(normal,board,camera,letters,letters,{},0,true);
        renderer.draw(selected,board,camera,letters,letters,{0},0,true);
        renderer.draw(again,board,camera,letters,letters,{},0,true);CHECK(again.pixels==normal.pixels);
        auto projected=[&](int x,int y,int z){return camera.project((1-int(side))*55000+x,(int(side)-1)*55000+y,z,100000,5,4);};
        const auto top=projected(35000,35000,-50000),shoulder=projected(0,0,-55000);
        CHECK(renderer.cellAt(camera,top.x,top.y,side)==0 && renderer.cellAt(camera,shoulder.x,shoulder.y,side)==0);
        const auto* color=selected.row(top.y)+top.x*4;CHECK(color[0]==245 && color[1]==61 && color[2]==61);
        const auto* a=normal.row(shoulder.y)+shoulder.x*4;const auto* b=selected.row(shoulder.y)+shoulder.x*4;CHECK(std::equal(a,a+4,b));
        const auto other=renderer.cellCenter(camera,1,side);a=normal.row(other.y)+other.x*4;b=selected.row(other.y)+other.x*4;CHECK(std::equal(a,a+4,b));
        const size_t frontCell=side*(side-1);
        selected.create(800,600,PixelFormat::RGBA32);renderer.draw(selected,board,camera,letters,letters,{frontCell},0,true);
        const auto front=camera.project((1-int(side))*55000,(1-int(side))*55000-50000,0,100000,5,4);
        CHECK(renderer.cellAt(camera,front.x,front.y,side)==frontCell);
        a=normal.row(front.y)+front.x*4;b=selected.row(front.y)+front.x*4;CHECK(std::equal(a,a+4,b));
        CHECK(selected.pixels!=normal.pixels);
        CHECK((mesh.materials[0].diffuse==std::array<double,4>{.8,.7,.6,1}));
    }
}
void specularMaterials() {
    const auto black=atlas(0,0,0);
    CameraParameters parameters;parameters.position={0,0,-8};CameraProjection camera(parameters);
    for(bool master:{false,true})for(bool rounded:{false,true})for(bool gouraud:{false,true}) {
        auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        for(auto& normal:g.mesh.normals)normal={.289,.866,-.408};
        for(auto& material:g.mesh.materials){material.diffuse={0,0,0,1};material.emissive={};material.specular={1,.5,0};material.power=50;}
        const auto saved=g.mesh.materials;const size_t side=master?5:4;
        Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        auto draw=[&](const CubeGeometry& input,bool lighting=true,const std::vector<size_t>& selected=std::vector<size_t>{}) {
            CubeRenderer renderer;CHECK(!renderer.prepare(input));Surface screen;screen.create(800,600,PixelFormat::RGBA32);
            renderer.draw(screen,board,camera,black,black,selected,0,true,lighting,gouraud);return screen;
        };
        auto brightness=[](const Surface& screen){uint64_t sum=0;for(size_t i=0;i<screen.pixels.size();i+=4)sum+=screen.pixels[i]+screen.pixels[i+1]+screen.pixels[i+2];return sum;};
        const auto shiny=draw(g),selected=draw(g,true,{0}),unlit=draw(g,false);
        CHECK(brightness(shiny)>0 && brightness(unlit)==0 && shiny.pixels==selected.pixels);
        CubeRenderer pick;CHECK(!pick.prepare(g));
        const auto p=pick.cellCenter(camera,side*(side/2)+side/2,side);const auto* pixel=shiny.row(p.y)+p.x*4;
        CHECK(pixel[0]>10 && pixel[1]>0 && pixel[0]>pixel[1] && pixel[2]==0); // additive over a black letter texture
        for(size_t cell=0;cell<side*side;++cell){const auto center=pick.cellCenter(camera,cell,side);CHECK(pick.cellAt(camera,center.x,center.y,side)==cell);}
        auto broad=g;for(auto& material:broad.mesh.materials)material.power=2;
        CHECK(brightness(draw(broad))>brightness(shiny));
        auto disabled=g;for(auto& material:disabled.mesh.materials)material.power=0;CHECK(brightness(draw(disabled))==0);
        disabled=g;for(auto& material:disabled.mesh.materials)material.specular={};CHECK(brightness(draw(disabled))==0);
        auto back=g;for(auto& normal:back.mesh.normals)for(auto& n:normal)n=-n;CHECK(brightness(draw(back))==0);
        for(size_t i=3;i<shiny.pixels.size();i+=4)CHECK(shiny.pixels[i]==unlit.pixels[i]);
        CHECK(g.mesh.materials.size()==saved.size());for(size_t i=0;i<saved.size();++i)CHECK(g.mesh.materials[i].diffuse==saved[i].diffuse && g.mesh.materials[i].specular==saved[i].specular && g.mesh.materials[i].power==saved[i].power);
    }
}
void normalLengths() {
    auto letters=atlas(173,131,97),qu=atlas(91,137,179);
    Mesh mesh;CHECK(!readMesh(fixtures::varyingNormalsCubeMesh(),mesh));
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        CubeGeometry original;CHECK(!original.prepare(mesh,1));
        if(rounded)original.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        CubeRenderer reference;CHECK(!reference.prepare(original));
        DiceSet dice;dice.side=master?5:4;dice.dice.resize(dice.side*dice.side,{"A","B","C","D","E","QU"});
        Board board;CHECK(!Board::generate(dice,6551,board));
        for(double scale:{.96,1.04}) {
            auto scaled=original;
            // Vary length independently for different normals, retaining all
            // directions, topology, materials and allowed validation bounds.
            for(size_t i=0;i<scaled.mesh.normals.size();++i)for(double& value:scaled.mesh.normals[i])value*=(i%2 && (scale<1 || i>=6))?scale:1;
            const auto untouched=scaled.mesh.normals;
            CubeRenderer normalized;if(auto error=normalized.prepare(scaled)){test::fail(error.message);continue;}CHECK(scaled.mesh.normals==untouched);
            for(size_t frame:{37u,42u,43u})for(bool gouraud:{false,true})for(bool lighting:{false,true}) {
                Surface expected,actual;expected.create(800,600,PixelFormat::RGBA32);actual=expected;
                const CameraProjection camera(classicLidView(master,frame).camera);
                const std::vector<size_t> selection={0,dice.side*(dice.side-1)};
                reference.draw(expected,board,camera,letters,qu,selection,6551,false,lighting,gouraud);
                normalized.draw(actual,board,camera,letters,qu,selection,6551,false,lighting,gouraud);
                CHECK(expected.pixels==actual.pixels);
                for(size_t cell=0;cell<dice.side*dice.side;++cell) {
                    const auto p=reference.cellCenter(camera,board,cell,6551,false);
                    CHECK(normalized.cellAt(camera,board,p.x,p.y,6551,false)==cell);
                }
            }
        }
    }
}
void lightingModes() {
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        for(auto& material:g.mesh.materials)material.emissive={.05,.1,.15};
        auto inverted=g;for(auto& normal:inverted.mesh.normals)for(auto& value:normal)value=-value;
        CubeRenderer a,b;CHECK(!a.prepare(g) && !b.prepare(inverted));
        const size_t side=master?5:4;Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        auto white=atlas(255,255,255);CameraProjection camera(classicLidView(master,43).camera);
        Surface off,other,on,explicitOn;off.create(800,600,PixelFormat::RGBA32);other=on=explicitOn=off;
        a.draw(off,board,camera,white,white,{},0,true,false);
        b.draw(other,board,camera,white,white,{},0,true,false);CHECK(off.pixels==other.pixels);
        a.draw(on,board,camera,white,white,{},0,true);
        a.draw(explicitOn,board,camera,white,white,{},0,true,true);CHECK(on.pixels==explicitOn.pixels && on.pixels!=off.pixels);
        const auto center=a.cellCenter(camera,0,side);auto* pixel=off.row(center.y)+center.x*4;
        CHECK(pixel[0]==204 && pixel[1]==179 && pixel[2]==153);
        off.create(800,600,PixelFormat::RGBA32);a.draw(off,board,camera,white,white,{0},0,true,false);
        pixel=off.row(center.y)+center.x*4;CHECK(pixel[0]==204 && pixel[1]==51 && pixel[2]==51);
        CHECK(a.cellAt(camera,center.x,center.y,side)==0);
    }
}
void renderQuality(const std::filesystem::path& tmp) {
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        Mesh mesh;CHECK(!readMesh(fixtures::varyingNormalsCubeMesh(),mesh));CubeGeometry g;CHECK(!g.prepare(mesh,1));
        if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        CubeRenderer renderer;CHECK(!renderer.prepare(g));
        const size_t side=master?5:4;Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        auto white=atlas(255,255,255);CameraProjection camera(classicLidView(master,43).camera);
        Surface high,low,explicitHigh;high.create(800,600,PixelFormat::RGBA32);low=explicitHigh=high;
        renderer.draw(high,board,camera,white,white,{},0,true,true);
        renderer.draw(explicitHigh,board,camera,white,white,{},0,true,true,true);CHECK(high.pixels==explicitHigh.pixels);
        renderer.draw(low,board,camera,white,white,{},0,true,true,false);CHECK(low.pixels!=high.pixels);
        auto sample=[&](const Surface& image,int x,int y){const auto p=camera.project((1-int(side))*55000+x,(int(side)-1)*55000+y,-50000,100000,5,4);CHECK(renderer.cellAt(camera,p.x,p.y,side)==0);return image.row(p.y)[p.x*4];};
        CHECK(sample(low,-30000,-30000)==sample(low,-10000,-30000));
        CHECK(sample(low,30000,30000)==sample(low,10000,30000));
        CHECK(sample(low,-30000,-30000)==sample(low,30000,30000)); // one provoking colour survives the alternate ear diagonal
        CHECK(sample(high,-30000,-30000)<sample(high,-10000,-30000));
        for(int y=0;y<512;++y)for(int x=0;x<512;++x){auto* pixel=white.rgba.data()+(y*512+x)*4;pixel[0]=uint8_t(x/2);pixel[1]=uint8_t(y/2);}
        for(const auto& selected:{std::vector<size_t>{},std::vector<size_t>{0}}){
            high.create(800,600,PixelFormat::RGBA32);low=high;
            renderer.draw(high,board,camera,white,white,selected,0,true,false,true);
            renderer.draw(low,board,camera,white,white,selected,0,true,false,false);CHECK(high.pixels==low.pixels);
        }
        const auto root=tmp/(std::to_string(master)+std::to_string(rounded));fixtures::artworkInstall(root);
        fixtures::write(root/(rounded?"Scripts/Rounded.x":"Scripts/Die.x"),fixtures::varyingNormalsCubeMesh(rounded?7.2:1));
        Resources resources;Dictionary words;CHECK(!resources.open(root) && !resources.dictionary("Dicts/English.dic",words));
        ClassicRound round(words);CHECK(!round.board(board) && !round.start(0));
        image::Image letters,qu;CHECK(!resources.image("Textures/Letters.bmp",letters) && !resources.image("Textures/LettersQu.bmp",qu));
        ClassicOptions options;options.variant=master?ClassicVariant::Master:ClassicVariant::Original;options.cubeStyle=rounded?ClassicCubeStyle::Rounded:ClassicCubeStyle::Angular;
        for(int phase=0;phase<3;++phase){
            if(phase==2)round.finish();
            for(bool lighting:{false,true}){
                std::vector<uint8_t> baseline;
                for(bool gouraud:{true,false}){
                    options.lighting=lighting;options.renderQuality=gouraud?ClassicRenderingQuality::High:ClassicRenderingQuality::Low;
                    ClassicArtwork art;CHECK(!art.open(resources,root,options,{}));Surface screen;screen.create(800,600,PixelFormat::RGBA32);
                    if(phase==1)art.drawTransition(screen,board,43,letters,qu,0);
                    else art.draw(screen,round,0,180000,letters,qu,{0},0,0);
                    if(gouraud)baseline=screen.pixels;else CHECK((screen.pixels!=baseline)==lighting);
                }
            }
        }
    }
}
void physicalDice() {
    const DieAxis up={0,0,-1};
    for(bool rounded:{false,true})for(size_t face=0;face<6;++face)for(unsigned spin=0;spin<4;++spin) {
        const auto pose=settledDiePose(face,spin,rounded);CHECK(pose.source(dieFaceAxes[face])==up);
        for(size_t a=0;a<3;++a)for(size_t b=0;b<3;++b){int dot=0;for(size_t k=0;k<3;++k)dot+=pose.rows[a][k]*pose.rows[b][k];CHECK(dot==(a==b?1:0));}
        auto cycle=pose;for(int n=0;n<4;++n)cycle=spinDie(cycle,1);CHECK(cycle.rows==pose.rows);
    }
    for(size_t face=0;face<6;++face)CHECK((settledDiePose(face,0,false).rows!=settledDiePose(face,0,true).rows)==(face==2 || face==4));
    auto letters=atlas(200,100,50),qu=atlas(40,200,80);
    for(bool rounded:{false,true})for(bool master:{false,true}) {
        const size_t side=master?5:4;auto g=geometry();if(rounded)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        CubeRenderer renderer;CHECK(!renderer.prepare(g));CameraProjection camera(classicLidView(master,43).camera);
        DiceSet dice;dice.side=side;std::array<std::string,6> faces={"A","B","C","D","E","QU"};dice.dice.resize(side*side,faces);
        for(uint32_t seed:{1u,6551u}) {
            Board board;CHECK(!Board::generate(dice,seed,board));Board manual;CHECK(!manual.set(side,board.faces()));
            Surface a,b;a.create(800,600,PixelFormat::RGBA32);b=a;
            renderer.draw(a,board,camera,letters,qu,{},seed,true);renderer.draw(b,manual,camera,letters,qu,{},seed,true);
            CHECK(a.pixels!=b.pixels); // generated dice have real side lettering
            for(bool orient:{false,true}) {
                for(size_t i=0;i<side*side;++i) {
                    const auto p=renderer.cellCenter(camera,board,i,seed,orient);CHECK(renderer.cellAt(camera,board,p.x,p.y,seed,orient)==i);
                    if(orient){const auto* color=a.row(p.y)+p.x*4;CHECK(color[0]==(board.faces()[i]=="QU"?38:192));}
                }
            }
            b=a;renderer.draw(b,board,camera,letters,qu,{},seed,false);CHECK(a.pixels!=b.pixels);
            auto gradient=letters;
            for(int y=0;y<512;++y)for(int x=0;x<512;++x) {
                auto* pixel=gradient.rgba.data()+(y*512+x)*4;
                pixel[0]=uint8_t((x-(x*6/512)*512/6)*2);pixel[1]=uint8_t((y-(y*6/512)*512/6)*2);
            }
            renderer.draw(b,board,camera,gradient,gradient,{},seed,true);
            for(size_t i=0;i<side*side;++i) {
                auto sample=[&](int dx,int dy,int channel){const auto p=camera.project((int(i%side)*2+1-int(side))*55000+dx,(int(side)-int(i/side)*2-1)*55000+dy,-50000,100000,5,4);return b.row(p.y)[p.x*4+channel];};
                CHECK(sample(-20000,0,0)<sample(20000,0,0));
                CHECK(sample(0,20000,1)<sample(0,-20000,1)); // all six upward groups remain upright
            }
        }
    }
}
void sideTexture() {
    // Both styles share an invented geometric cube. An asymmetric atlas makes
    // a horizontal mirror visible independently of letter shape and material.
    auto gradient=atlas(0,100,50);
    for(int y=0;y<512;++y)for(int x=0;x<512;++x)gradient.rgba[(y*512+x)*4]=uint8_t((x-(x*6/512)*512/6)*2);
    DiceSet dice;dice.side=4;std::array<std::string,6> faces;faces.fill("A");dice.dice.resize(16,faces);
    Board board;uint32_t seed=0;
    do {CHECK(!Board::generate(dice,seed++,board));}while(board.rolledDice()[12].upward!=5 && seed<100);
    CHECK(board.rolledDice()[12].upward==5);
    CameraProjection camera(classicLidView(false,43).camera);
    std::array<std::array<int,2>,2> red{};
    for(size_t style=0;style<2;++style) {
        auto g=geometry();if(style)g.appliedScale=classicCubeMeshScale(classicCubeMeshPaths[0]);
        CubeRenderer renderer;CHECK(!renderer.prepare(g));Surface screen;screen.create(800,600,PixelFormat::RGBA32);
        renderer.draw(screen,board,camera,gradient,gradient,{},seed-1,true);
        for(size_t k=0;k<2;++k) {
            // Bottom-row cell 12: its visible front is source +Z (input 2).
            const auto p=camera.project(-165000+(k?20000:-20000),-215000,0,100000,5,4);
            CHECK(renderer.cellAt(camera,board,p.x,p.y,seed-1,true)==12);
            red[style][k]=screen.row(p.y)[p.x*4];
        }
    }
    CHECK(red[0][0]>red[0][1]);CHECK(red[1][0]<red[1][1]);
}
void styleChoice(const std::filesystem::path& tmp) {
    for(bool master:{false,true})for(bool rounded:{false,true})for(bool lighting:{false,true})for(bool gouraud:{false,true}) {
        const auto root=tmp/(std::to_string(master)+std::to_string(rounded)+std::to_string(lighting)+std::to_string(gouraud));fixtures::artworkInstall(root);
        const auto chosen=rounded?"Scripts/Rounded.x":"Scripts/Die.x",other=rounded?"Scripts/Die.x":"Scripts/Rounded.x";
        // This numeric selection check isolates diffuse lighting; the dedicated
        // highlight case above exercises nonzero material power separately.
        auto matte=fixtures::cubeMesh(rounded?7.2:1);
        for(size_t at=0;(at=matte.find(";; 8;",at))!=std::string::npos;++at)matte[at+3]='0';
        fixtures::write(root/chosen,matte);fixtures::write(root/other,"malformed unselected mesh");
        Resources resources;CHECK(!resources.open(root));ClassicOptions options;
        options.variant=master?ClassicVariant::Master:ClassicVariant::Original;options.autoOrient=false;
        options.cubeStyle=rounded?ClassicCubeStyle::Rounded:ClassicCubeStyle::Angular;options.lighting=lighting;options.renderQuality=gouraud?ClassicRenderingQuality::High:ClassicRenderingQuality::Low;
        ClassicArtwork art;CHECK(!art.open(resources,root,options,{}) && art.usesCubeMesh());
        DiceSet dice;Board board;CHECK(!resources.diceSet(options.dice(),dice));CHECK(!Board::generate(dice,6551,board));
        for(size_t i=0;i<board.faces().size();++i){const auto p=art.cellCenter(i,board,6551);CHECK(art.cellAt(p.x,p.y,board,6551)==i);}
        GameTarget target;target.path=root;target.savePath=tmp/("save-"+std::to_string(master)+std::to_string(rounded)+std::to_string(lighting)+std::to_string(gouraud));
        target.settings={{"classic_seed","6551"},{"classic_variant",master?"master":"original"},{"classic_cube_style",rounded?"rounded":"angular"},{"classic_auto_orient","0"},{"classic_animations","0"},{"classic_sound","0"}};
        fixtures::ScriptedSystem sys;sys.events=[&](size_t f)->std::vector<Event>{using namespace fixtures;
            if(f==0)return {keyEvent(key::Return)};
            if(f==1){std::vector<Event> events;for(size_t i=0;i<4;++i){const auto p=art.cellCenter(i,board,6551);events.push_back(mouseEvent(EventType::MouseDown,p.x,p.y));}return events;}
            if(f==2)return {mouseEvent(EventType::MouseDown,700,300)};
            if(f==3)return {keyEvent(key::F1)};
            if(f==4)return {keyEvent(key::Escape)};
            return {};
        };
        target.settings["classic_lighting"]=lighting?"1":"0";target.settings["classic_render_quality"]=gouraud?"high":"low";
        sys.present=[&](const Surface& frame,size_t f){if(f==1){const auto p=art.cellCenter(0,board,6551);CHECK(frame.row(p.y)[p.x*4+1]==(lighting?57:48));}};
        ClassicGame game(sys,target);CHECK(!game.run());HighScores scores;CHECK(!scores.load(target.savePath,target.path));CHECK(scores.table().size()==1 && scores.table()[0].score==1);
        options.cubeStyle=ClassicCubeStyle::Automatic;
        const auto automatic=art.open(resources,root,options,{});CHECK(bool(automatic)==!rounded);
        options.cubeStyle=rounded?ClassicCubeStyle::Angular:ClassicCubeStyle::Rounded;
        CHECK(bool(art.open(resources,root,options,{})) && !art.active());
        std::filesystem::remove(root/chosen);options.cubeStyle=rounded?ClassicCubeStyle::Rounded:ClassicCubeStyle::Angular;
        const auto missing=art.open(resources,root,options,{});CHECK(bool(missing) && missing.message.find("missing")!=std::string::npos && !art.active());
        options.artwork=false;CHECK(!art.open(resources,root,options,{}) && !art.active());
        std::filesystem::remove(root/other);options.artwork=true;options.cubeStyle=ClassicCubeStyle::Automatic;
        CHECK(!art.open(resources,root,options,{}) && art.active() && !art.usesCubeMesh());
    }
}
void pausedCover(const std::filesystem::path& tmp) {
    for(bool master:{false,true})for(int style=0;style<3;++style) {
        const auto root=tmp/(std::to_string(master)+std::to_string(style));fixtures::artworkInstall(root);
        if(style)fixtures::write(root/(style==1?"Scripts/Rounded.x":"Scripts/Die.x"),fixtures::cubeMesh(style==1?7.2:1));
        Resources resources;CHECK(!resources.open(root));ClassicOptions options;options.variant=master?ClassicVariant::Master:ClassicVariant::Original;options.autoOrient=false;
        ClassicArtwork art;CHECK(!art.open(resources,root,options,{}));
        Dictionary dictionary;DiceSet dice;Board board;image::Image letters,qu;
        CHECK(!resources.dictionary("Dicts/English.dic",dictionary));CHECK(!resources.diceSet(options.dice(),dice));CHECK(!Board::generate(dice,6551,board));
        CHECK(!resources.image("Textures/Letters.bmp",letters));CHECK(!resources.image("Textures/LettersQu.bmp",qu));
        ClassicRound round(dictionary);CHECK(!round.board(board));
        Surface ready,playing,covered,resumed;ready.create(800,600,PixelFormat::RGBA32);playing=covered=resumed=ready;
        art.draw(ready,round,0,180000,letters,qu,{},0,6551);CHECK(!round.start(0));
        art.draw(playing,round,0,180000,letters,qu,{0},0,6551);
        art.draw(covered,round,0,180000,letters,qu,{0},0,6551,"PLAYER 1",nullptr,true);
        CHECK(covered.pixels==ready.pixels && covered.pixels!=playing.pixels);
        art.draw(resumed,round,0,180000,letters,qu,{0},0,6551);CHECK(resumed.pixels==playing.pixels);
        CHECK(round.phase()==RoundPhase::Playing && round.board().faces()==board.faces());
        GameTarget target;target.path=root;target.savePath=tmp/("save-"+std::to_string(master)+std::to_string(style));
        target.settings={{"classic_seed","6551"},{"classic_variant",master?"master":"original"},{"classic_auto_orient","0"},{"classic_animations","0"},{"classic_sound","0"}};
        fixtures::ScriptedSystem sys;std::array<uint8_t,4> before{},paused{},after{};
        sys.events=[](size_t f)->std::vector<Event>{using namespace fixtures;
            if(f==0)return {keyEvent(key::Return)};
            if(f==1)return {textEvent("AAAA")};
            if(f==2)return {mouseEvent(EventType::MouseDown,700,570),mouseEvent(EventType::MouseDown,700,570)}; // second click must wait for a displayed paused view
            if(f==3)return {mouseEvent(EventType::MouseDown,400,360),keyEvent(key::Return)}; // retired modal target cannot resume
            if(f==4)return {mouseEvent(EventType::MouseDown,700,570),keyEvent(key::Return)}; // do not submit preserved input yet
            if(f==5)return {keyEvent(key::Return)};
            if(f==6)return {keyEvent(key::F1)};
            if(f==7)return {keyEvent(key::Escape)};
            return {};
        };
        sys.present=[&](const Surface& frame,size_t f){
            // The old floating panel occupied this part of the installed lid.
            if(f==2 || f==3)for(int y=240;y<390;++y)
                CHECK(std::equal(frame.row(y)+230*4,frame.row(y)+570*4,covered.row(y)+230*4));
            auto* pixel=frame.row(440)+200*4;if(f==1)std::copy_n(pixel,4,before.begin());if(f==2)std::copy_n(pixel,4,paused.begin());if(f==5)std::copy_n(pixel,4,after.begin());};
        ClassicGame game(sys,target);CHECK(!game.run());CHECK(before==after && before!=paused);
        CHECK(sys.hashes.size()==7);if(sys.hashes.size()==7)CHECK(sys.hashes[2]==sys.hashes[3]);
        CHECK(std::equal(paused.begin(),paused.end(),covered.row(440)+200*4));
        HighScores scores;CHECK(!scores.load(target.savePath,target.path));CHECK(scores.table().size()==1 && scores.table()[0].score==1);
    }
}
void pauseMotion(const std::filesystem::path& tmp) {
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        const auto root=tmp/(std::to_string(master)+std::to_string(rounded));fixtures::artworkInstall(root);
        fixtures::write(root/(rounded?"Scripts/Rounded.x":"Scripts/Die.x"),fixtures::cubeMesh(rounded?7.2:1));
        fixtures::write(root/"Waves/Clasical.wav",fixtures::wave());
        GameTarget target;target.path=root;target.savePath=tmp/("save-"+std::to_string(master)+std::to_string(rounded));
        target.settings={{"classic_seed","6551"},{"classic_variant",master?"master":"original"},{"classic_music","0"},{"classic_sound","0"},{"classic_seconds","60"}};
        fixtures::ScriptedSystem sys;sys.audioSupported=true;
        sys.clock=[](size_t f){const uint64_t times[]={0,4400,4500,4600,4600,2000000,2000000,2001000,2001010,2002310,2002320,2002330};return times[std::min(f,size_t(11))];};
        sys.events=[](size_t f)->std::vector<Event>{using namespace fixtures;
            if(f==0)return {keyEvent(key::Return)};
            if(f==1)return {textEvent("AAAA")};
            if(f==2)return {mouseEvent(EventType::MouseDown,700,570)};
            if(f==3)return {mouseEvent(EventType::MouseDown,700,570)}; // cannot resume during closing
            if(f==4){Event e;e.type=EventType::FocusLost;return {e};}
            if(f==6){Event e;e.type=EventType::FocusGained;return {e,mouseEvent(EventType::MouseDown,700,570)};}
            if(f==8)return {mouseEvent(EventType::MouseDown,700,570)};
            if(f==9)return {keyEvent(key::Return)};
            if(f==10)return {keyEvent(key::F1)};
            if(f==11)return {keyEvent(key::Escape)};
            return {};
        };
        std::array<uint8_t,4> playing{},closed{},result{};
        sys.present=[&](const Surface& screen,size_t f){const auto* p=screen.row(440)+200*4;if(f==1)std::copy_n(p,4,playing.begin());if(f==7)std::copy_n(p,4,closed.begin());if(f==10)std::copy_n(p,4,result.begin());};
        ClassicGame game(sys,target);CHECK(!game.run());CHECK(sys.hashes.size()==11 && sys.audioHashes.size()==11);
        if(sys.hashes.size()==11){CHECK(sys.hashes[2]!=sys.hashes[3] && sys.hashes[3]==sys.hashes[6]);CHECK(sys.hashes[7]!=sys.hashes[8]);}
        CHECK(playing==result && playing!=closed); // finishing never closes the lid
        const std::vector<int16_t> silence(512);const auto quiet=test::Hash().bytes(silence.data(),silence.size()*sizeof(int16_t)).hex();
        if(sys.audioHashes.size()==11){CHECK(sys.audioHashes[4]==quiet && sys.audioHashes[5]==quiet);CHECK(sys.audioHashes[2]!=quiet && sys.audioHashes[7]!=quiet && sys.audioHashes[8]!=quiet);}
        HighScores scores;CHECK(!scores.load(target.savePath,target.path));CHECK(scores.table().size()==1 && scores.table()[0].score==1);
    }
}
void layout(const std::filesystem::path& tmp) {
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        const auto root=tmp/(std::to_string(master)+std::to_string(rounded));fixtures::artworkInstall(root);
        ClassicOptions options;options.variant=master?ClassicVariant::Master:ClassicVariant::Original;
        Resources resources;CHECK(!resources.open(root));ClassicArtwork old,art;CHECK(!old.open(resources,root,options,{}));CHECK(!old.usesCubeMesh());
        const auto path=rounded?"Scripts/Rounded.x":"Scripts/Die.x";fixtures::write(root/path,fixtures::cubeMesh(rounded?7.2:1));
        CHECK(!resources.open(root));
        if(auto error=art.open(resources,root,options,{})){test::fail(error.message);continue;}
        CHECK(art.usesCubeMesh());
        image::Image letters,qu;Dictionary dictionary;CHECK(!resources.image("Textures/Letters.bmp",letters));CHECK(!resources.image("Textures/LettersQu.bmp",qu));
        CHECK(!resources.dictionary("Dicts/English.dic",dictionary));Board board;CHECK(!board.set(options.side(),std::vector<std::string>(options.side()*options.side(),"A")));
        ClassicRound round(dictionary);CHECK(!round.board(board));CHECK(!round.start(0));Surface screen,control;screen.create(800,600,PixelFormat::RGBA32);control=screen;
        old.draw(control,round,0,180000,letters,qu,{},0);art.draw(screen,round,0,180000,letters,qu,{},0);CHECK(screen.pixels!=control.pixels);
        for(int y=0;y<600;++y)CHECK(std::equal(screen.row(y)+621*4,screen.row(y)+800*4,control.row(y)+621*4));
        for(size_t i=0;i<options.side()*options.side();++i){const auto p=art.cellCenter(i,options.side());CHECK(art.cellAt(p.x,p.y,options.side())==i);}
        for(size_t frame:{34u,37u,43u,44u,51u,52u}) {
            std::fill(screen.pixels.begin(),screen.pixels.end(),uint8_t(17));art.drawTransition(screen,board,frame,letters,qu,1);
            const auto view=classicLidView(master,frame);size_t changed=0;
            for(int y=0;y<600;++y)for(int x=0;x<800;++x)if(screen.row(y)[x*4+3]!=17) {
                ++changed;CHECK(view.visible && x*4/5>=view.clip[0] && x*4/5<view.clip[2] && y*4/5>=view.clip[1] && y*4/5<view.clip[3]);
            }
            if(frame==43)CHECK(changed>0);
            if(frame==52)CHECK(!changed);
        }
        GameTarget target;target.path=root;target.savePath=tmp/("save-"+std::to_string(master)+std::to_string(rounded));target.settings={{"classic_seed","6551"},{"classic_variant",master?"master":"original"},{"classic_animations","0"},{"classic_sound","0"}};
        fixtures::ScriptedSystem sys;sys.events=[&](size_t f)->std::vector<Event>{using namespace fixtures;
            if(f==0)return {keyEvent(key::Return)};
            if(f==1){std::vector<Event> events;for(size_t i=0;i<4;++i){const auto p=art.cellCenter(i,options.side());events.push_back(mouseEvent(EventType::MouseDown,p.x,p.y));}return events;}
            if(f==2)return {mouseEvent(EventType::MouseDown,700,300)};
            if(f==3)return {keyEvent(key::F1)};
            if(f==4)return {keyEvent(key::Escape)};
            return {};
        };
        ClassicGame game(sys,target);if(auto error=game.run()){test::fail(error.message);continue;}HighScores scores;CHECK(!scores.load(target.savePath,target.path));CHECK(scores.table().size()==1 && scores.table()[0].score==1);
        fixtures::write(root/"Scripts/Rounded.x","malformed mesh");CHECK(bool(art.open(resources,root,options,{})) && !art.active());
        options.artwork=false;CHECK(!art.open(resources,root,options,{}) && !art.usesCubeMesh());
    }
}
}
static const test::Suite suite("boggle.unit.cube_renderer",{
    {"atlas tile endpoints use exact sixths and clamp safely at the outer edge",[](const auto&){atlasEndpoints();}},
    {"normalized atlas sixths preserve every English letter/Qu centre through face subdivision",[](const auto&){fractionalTextureCoordinates();}},
    {"shared edges keep face-order-independent colour and watertight coverage in both windings",[](const auto&){sharedEdges();}},
    {"additive coloured highlights, shininess, black textures, selection and lighting guards",[](const auto&){specularMaterials();}},
    {"lighting is independent of valid exported normal length in both qualities and camera poses",[](const auto&){normalLengths();}},
    {"flat source-face colour, stable UV/depth, default High and all artwork phases",renderQuality},
    {"unlit materials ignore normals/emission, preserve red selection, and keep default lighting",[](const auto&){lightingModes();}},
    {"selection recolours letter material before lighting, leaving shoulders and other cubes intact",[](const auto&){selectionMaterial();}},
    {"convex/concave/folded polygons, collinear corners and invalid input",[](const auto&){topology();}},
    {"depth, Gouraud materials, Qu, rotation, centers, hit testing and clipping",[](const auto&){raster();}},
    {"physical die faces, rigid poses, side lettering and rotated picking",[](const auto&){physicalDice();}},
    {"rounded side bitmap mirror differs from angular template",[](const auto&){sideTexture();}},
    {"explicit styles, missing assets, ignored alternatives and mouse scoring",styleChoice},
    {"manual pause covers installed boards and resumes their existing pose",pausedCover},
    {"animated pause, focus-only music suspension, preserved input and no end closing",pauseMotion},
    {"both meshes and variants, lid masks, word entry, scoring and opt-out",layout},
});
