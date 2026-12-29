// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/cube_renderer.h"
#include "engines/boggle/classic/orientation.h"
#include "common/font.h"
#include <algorithm>
#include <cmath>
#include <numeric>
namespace reluva::boggle {
namespace {
// The original normal selection path recolours the upward letter group
// before lighting; other materials retain their colours (0x442600).
constexpr std::array<double,3> selectedLetterDiffuse{double(.8f),double(.2f),double(.2f)};
struct Placement {DiePose base,pose;size_t upward=5;bool known=false;};
Placement placement(const Board* board,size_t cell,uint32_t seed,bool autoOrient,bool rounded) {
    Placement result;const unsigned turns=cubeQuarterTurns(seed,cell,autoOrient);
    if(board && board->rolledDice().size()==board->faces().size() && cell<board->rolledDice().size()) {
        result.known=true;result.upward=board->rolledDice()[cell].upward;
        result.base=settledDiePose(result.upward,0,rounded);
    } else result.base=canonicalDiePose();
    result.pose=spinDie(result.base,turns);return result;
}
// Mesh normals are directions, so their exported length must not change the
// light response. CubeGeometry has already rejected zero/nonfinite normals.
std::array<double,3> unitNormal(std::array<double,3> n) {
    double squared=0;for(double v:n)squared+=v*v;
    const double length=std::sqrt(squared);for(double& v:n)v/=length;
    return n;
}
Color illuminate(const std::array<double,3>& normal,const std::array<double,3>& diffuse,const std::array<double,3>& emissive) {
    const double intensity=.7+std::max(0.,normal[0]*.5+normal[1]*(-.7071067811865475)+normal[2]*(-.5));
    return {uint8_t(std::lround(std::clamp(diffuse[0]*intensity+emissive[0],0.,1.)*255)),
            uint8_t(std::lround(std::clamp(diffuse[1]*intensity+emissive[1],0.,1.)*255)),
            uint8_t(std::lround(std::clamp(diffuse[2]*intensity+emissive[2],0.,1.)*255))};
}
// Independent Blinn-Phong material highlights. Diffuse and specular remain
// separate vertex colours so texture ink does not tint the reflected light.
Color highlight(const std::array<double,3>& normal,const std::array<double,3>& eye,
                const std::array<double,3>& position,const std::array<double,3>& specular,double power) {
    if(power<=0 || (specular[0]==0 && specular[1]==0 && specular[2]==0) ||
       normal[0]*.5-normal[1]*.7071067811865475-normal[2]*.5<=0)return {0,0,0};
    std::array<double,3> view;double squared=0;
    for(size_t a=0;a<3;++a){view[a]=eye[a]-position[a];squared+=view[a]*view[a];}
    if(squared<1e-20)return {0,0,0};
    const double length=std::sqrt(squared);
    const std::array<double,3> half={.5+view[0]/length,-.7071067811865475+view[1]/length,-.5+view[2]/length};
    squared=0;for(double v:half)squared+=v*v;if(squared<1e-20)return {0,0,0};
    double cosine=0;for(size_t a=0;a<3;++a)cosine+=normal[a]*half[a];
    const double strength=std::pow(std::clamp(cosine/std::sqrt(squared),0.,1.),power);
    return {uint8_t(std::lround(specular[0]*strength*255)),uint8_t(std::lround(specular[1]*strength*255)),uint8_t(std::lround(specular[2]*strength*255))};
}
std::array<double,3> worldPosition(const std::array<int,3>& position,size_t cell,size_t side) {
    return {double(position[0])/100000+(int(cell%side)*2+1-int(side))*.55,
            double(position[1])/100000+(int(side)-int(cell/side)*2-1)*.55,double(position[2])/100000};
}
using Point=std::array<double,2>;
double cross(Point a,Point b,Point c){return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);}
bool triangulate(const Mesh& mesh,const Mesh::Face& face,std::vector<std::array<size_t,3>>& out) {
    std::array<double,3> normal{};
    for(size_t i=0;i<face.size();++i){const auto& a=mesh.positions[face[i]];const auto& b=mesh.positions[face[(i+1)%face.size()]];
        for(size_t d=0;d<3;++d)normal[d]+=(a[(d+1)%3]-b[(d+1)%3])*(a[(d+2)%3]+b[(d+2)%3]);}
    if(face.size()==4) {
        double length=0;for(double v:normal)length+=v*v;length=std::sqrt(length);
        const auto& origin=mesh.positions[face[0]];double deviation=0;
        if(length>1e-12)for(auto i:face) {
            double distance=0;for(size_t d=0;d<3;++d)distance+=(mesh.positions[i][d]-origin[d])*normal[d];
            deviation=std::max(deviation,std::abs(distance)/length);
        }
        // Some supplied shoulder quads are genuinely folded in 3D. Preserve
        // their original-order diagonal rather than projecting them flat.
        if(deviation>1e-5){out={{{0,1,2}},{{0,2,3}}};return true;}
    }
    size_t drop=0;for(size_t d=1;d<3;++d)if(std::abs(normal[d])>std::abs(normal[drop]))drop=d;
    std::vector<Point> p;for(auto i:face)p.push_back({mesh.positions[i][(drop+1)%3],mesh.positions[i][(drop+2)%3]});
    constexpr double epsilon=1e-10;
    std::vector<size_t> remaining;
    for(size_t i=0;i<p.size();++i) {
        const auto a=p[i],b=p[(i+1)%p.size()];
        if(std::abs(a[0]-b[0])+std::abs(a[1]-b[1])>epsilon)remaining.push_back(i);
    }
    if(remaining.size()<3)return false;
    double area=0;for(size_t i=0;i<remaining.size();++i){const auto a=p[remaining[i]],b=p[remaining[(i+1)%remaining.size()]];area+=a[0]*b[1]-b[0]*a[1];}
    if(std::abs(area)<epsilon)return false;
    const double sign=area>0?1:-1;
    // Reject crossed boundaries rather than filling an ambiguous polygon.
    for(size_t i=0;i<remaining.size();++i)for(size_t j=i+2;j<remaining.size();++j) {
        if(i==0 && j+1==remaining.size())continue;
        const auto a=p[remaining[i]],b=p[remaining[(i+1)%remaining.size()]],c=p[remaining[j]],d=p[remaining[(j+1)%remaining.size()]];
        if(cross(a,b,c)*cross(a,b,d)<-epsilon && cross(c,d,a)*cross(c,d,b)<-epsilon)return false;
    }
    while(remaining.size()>3) {
        bool removed=false;
        for(size_t i=0;i<remaining.size();++i) {
            const size_t a=remaining[(i+remaining.size()-1)%remaining.size()],b=remaining[i],c=remaining[(i+1)%remaining.size()];
            const double turn=cross(p[a],p[b],p[c])*sign;
            if(std::abs(turn)<=epsilon){remaining.erase(remaining.begin()+i);removed=true;break;}
            if(turn<0)continue;
            bool occupied=false;
            for(auto n:remaining)if(n!=a && n!=b && n!=c && cross(p[a],p[b],p[n])*sign>=-epsilon &&
                cross(p[b],p[c],p[n])*sign>=-epsilon && cross(p[c],p[a],p[n])*sign>=-epsilon){occupied=true;break;}
            if(occupied)continue;
            out.push_back({a,b,c});remaining.erase(remaining.begin()+i);removed=true;break;
        }
        if(!removed || remaining.size()<3)return false;
    }
    if(std::abs(cross(p[remaining[0]],p[remaining[1]],p[remaining[2]]))>epsilon)out.push_back({remaining[0],remaining[1],remaining[2]});
    return !out.empty();
}
ProjectedVertex project(const CameraProjection& camera,const std::array<int,3>& p,size_t index,size_t side) {
    return camera.project(p[0]+(int(index%side)*2+1-int(side))*55000,
        p[1]+(int(side)-int(index/side)*2-1)*55000,p[2],100000,5,4);
}
int64_t edge(ProjectedVertex a,ProjectedVertex b,int x,int y){return int64_t(b.x-a.x)*(y-a.y)-int64_t(b.y-a.y)*(x-a.x);}
bool valid(ProjectedVertex p){return p.reciprocalDepth>0 && p.reciprocalDepth<=(int64_t(1)<<30) && std::abs(int64_t(p.x))<=4096 && std::abs(int64_t(p.y))<=4096;}
// Divide barycentric depth terms before interpolating attributes. This bounds
// every intermediate to portable int64_t even near the front clip plane.
std::array<int64_t,3> weights(const std::array<ProjectedVertex,3>& p,int x,int y) {
    const int64_t area=edge(p[0],p[1],p[2].x,p[2].y);if(!area)return {};
    const int64_t a=edge(p[1],p[2],x,y),b=edge(p[2],p[0],x,y),c=edge(p[0],p[1],x,y);
    if(area>0?(a<0 || b<0 || c<0):(a>0 || b>0 || c>0))return {};
    // Whole-coordinate pixel centres follow the top-left convention. Reverse
    // the edge direction for negative winding so adjacent, non-overlapping
    // triangles give their shared edge one owner in either orientation.
    auto owns=[&](ProjectedVertex from,ProjectedVertex to){
        if(area<0)std::swap(from,to);
        return to.y<from.y || (to.y==from.y && to.x>from.x);
    };
    if((a==0 && !owns(p[1],p[2])) || (b==0 && !owns(p[2],p[0])) || (c==0 && !owns(p[0],p[1])))return {};
    return {a*p[0].reciprocalDepth/area,b*p[1].reciprocalDepth/area,c*p[2].reciprocalDepth/area};
}
}
Error CubeRenderer::prepare(const CubeGeometry& geometry) {
    *this={};CubeGeometry checked;
    // Revalidate public input before dereferencing any resource-owned indices.
    if(auto error=checked.prepare(geometry.mesh,1))return error;
    CubeRenderer prepared;prepared.rounded_=geometry.appliedScale==classicCubeMeshScale(classicCubeMeshPaths[0]);
    const auto& mesh=checked.mesh;
    std::array<size_t,6> counts{};std::array<std::array<double,3>,6> centers{};std::array<double,6> tangentAreas{};
    constexpr std::array<int,6> inputFace={1,4,5,0,2,3};
    for(size_t f=0;f<mesh.faces.size();++f) {
        const auto& face=mesh.faces[f];std::vector<std::array<size_t,3>> tessellation;
        if(!triangulate(mesh,face,tessellation) || prepared.triangles_.size()+tessellation.size()>16384)
            return Error::fail("Unsupported Classic cube polygon topology at face "+std::to_string(f));
        int sideFace=-1;
        for(size_t axis=0;axis<6;++axis)if(mesh.faceMaterials[f]==checked.letters[axis])sideFace=inputFace[axis];
        const auto& material=mesh.materials[mesh.faceMaterials[f]];
        if(sideFace>=0)for(auto i:face){++counts[size_t(sideFace)];for(size_t a=0;a<3;++a)centers[size_t(sideFace)][a]+=mesh.positions[i][a];}
        for(const auto& t:tessellation) {
            Triangle triangle;triangle.face=sideFace;
            const auto& firstNormal=mesh.normals[mesh.normalFaces[f][0]];
            triangle.flatNormal=unitNormal({firstNormal[0],firstNormal[2],-firstNormal[1]});
            const auto& firstPosition=mesh.positions[face[0]];
            triangle.flatPosition={int(std::lround(firstPosition[0]*100000)),int(std::lround(firstPosition[2]*100000)),int(std::lround(-firstPosition[1]*100000))};
            triangle.specular=material.specular;triangle.power=material.power;
            triangle.diffuse={material.diffuse[0],material.diffuse[1],material.diffuse[2]};triangle.emissive=material.emissive;
            for(size_t k=0;k<3;++k) {
                const size_t corner=t[k],i=face[corner];const auto& p=mesh.positions[i];const auto& n=mesh.normals[mesh.normalFaces[f][corner]];
                auto& out=triangle.corners[k];
                // Canonical settled orientation: source +Y is the upward face
                // toward the camera (-Z), source +Z is the back of the tray.
                out.position={int(std::lround(p[0]*100000)),int(std::lround(p[2]*100000)),int(std::lround(-p[1]*100000))};
                // Rounded template faces +X,+Z,-X,+Y use mirrored U in the
                // measured loader contract. Apply it before deriving top axes.
                double u=mesh.texcoords[i][0];
                if(prepared.rounded_ && (sideFace==1 || sideFace==2 || sideFace==4 || sideFace==5))u=1-u;
                out.u=int(std::lround(u*65536));out.v=65536-int(std::lround(mesh.texcoords[i][1]*65536));
                out.normal=unitNormal({n[0],n[2],-n[1]});
            }
            if(sideFace>=0) {
                const auto& a=triangle.corners[0];const auto& b=triangle.corners[1];const auto& c=triangle.corners[2];
                const double u1=double(b.u-a.u)/65536,v1=double(b.v-a.v)/65536,u2=double(c.u-a.u)/65536,v2=double(c.v-a.v)/65536;
                const double determinant=u1*v2-u2*v1;const size_t faceIndex=size_t(sideFace);
                if(std::abs(determinant)>tangentAreas[faceIndex]+1e-12) {
                    tangentAreas[faceIndex]=std::abs(determinant);
                    for(size_t axis=0;axis<3;++axis) {
                        const double p1=double(b.position[axis]-a.position[axis])/100000,p2=double(c.position[axis]-a.position[axis])/100000;
                        prepared.tangents_[faceIndex][0][axis]=(p1*v2-p2*v1)/determinant;
                        prepared.tangents_[faceIndex][1][axis]=(p2*u1-p1*u2)/determinant;
                    }
                }
            }
            prepared.triangles_.push_back(triangle);
        }
    }
    for(size_t face=0;face<6;++face) {
        if(!counts[face])return Error::fail("Classic cube has a missing letter surface");
        const auto& center=centers[face];const double count=double(counts[face]);
        prepared.centers_[face]={int(std::lround(center[0]/count*100000)),int(std::lround(center[2]/count*100000)),int(std::lround(-center[1]/count*100000))};
    }
    *this=std::move(prepared);return Error::success();
}
std::array<int,4> CubeRenderer::topUv(size_t face,const DiePose& base) const {
    const auto u=base.canonical(tangents_[face][0]),v=base.canonical(tangents_[face][1]);
    if(std::abs(u[0])+std::abs(v[0])<1e-8 || std::abs(u[1])+std::abs(v[1])<1e-8)return {0,0,1,0};
    const int horizontal=std::abs(u[0])>=std::abs(v[0])?0:1,vertical=std::abs(u[1])>=std::abs(v[1])?0:1;
    if(horizontal==vertical)return {0,0,1,0};
    return {horizontal,(horizontal? v[0]:u[0])<0,vertical,(vertical? v[1]:u[1])>0};
}
ClassicPoint CubeRenderer::cellCenter(const CameraProjection& camera,size_t cell,size_t side) const {
    return center(camera,cell,side,nullptr,0,true);
}
ClassicPoint CubeRenderer::cellCenter(const CameraProjection& camera,const Board& board,size_t cell,uint32_t seed,bool autoOrient) const {
    return center(camera,cell,board.side(),&board,seed,autoOrient);
}
ClassicPoint CubeRenderer::center(const CameraProjection& camera,size_t cell,size_t side,const Board* board,uint32_t seed,bool autoOrient) const {
    if(!active() || (side!=4 && side!=5) || cell>=side*side)return {-1,-1};
    const auto frame=placement(board,cell,seed,autoOrient,rounded_);
    const auto p=project(camera,frame.pose.canonical(centers_[frame.upward]),cell,side);return valid(p)?ClassicPoint{p.x,p.y}:ClassicPoint{-1,-1};
}
std::optional<size_t> CubeRenderer::cellAt(const CameraProjection& camera,int x,int y,size_t side) const {
    return pick(camera,x,y,side,nullptr,0,true);
}
std::optional<size_t> CubeRenderer::cellAt(const CameraProjection& camera,const Board& board,int x,int y,uint32_t seed,bool autoOrient) const {
    return pick(camera,x,y,board.side(),&board,seed,autoOrient);
}
std::optional<size_t> CubeRenderer::pick(const CameraProjection& camera,int x,int y,size_t side,const Board* board,uint32_t seed,bool autoOrient) const {
    if(!active() || (side!=4 && side!=5) || x<0 || y<0 || x>=800 || y>=600)return {};
    int64_t nearest=0;std::optional<size_t> result;
    for(size_t cell=0;cell<side*side;++cell) {
        const auto frame=placement(board,cell,seed,autoOrient,rounded_);
        for(const auto& triangle:triangles_) {
            std::array<ProjectedVertex,3> p;bool clipped=false;
            for(size_t k=0;k<3;++k){p[k]=project(camera,frame.pose.canonical(triangle.corners[k].position),cell,side);clipped|=!valid(p[k]);}
            if(clipped)continue;
            const auto w=weights(p,x,y);const int64_t q=w[0]+w[1]+w[2];
            if(q>nearest){nearest=q;result=cell;}
        }
    }
    return result;
}
void CubeRenderer::draw(Surface& screen,const Board& board,const CameraProjection& camera,const image::Image& letters,
                        const image::Image& qu,const std::vector<size_t>& selected,uint32_t seed,bool autoOrient,bool lighting,bool gouraud) const {
    const size_t side=board.side();
    if(!active() || (side!=4 && side!=5) || screen.format!=PixelFormat::RGBA32 || screen.w<1 || screen.h<1 || screen.w>4096 || screen.h>4096 ||
       letters.w!=512 || letters.h!=512 || qu.w!=512 || qu.h!=512 ||
       letters.rgba.size()!=512*512*4 || qu.rgba.size()!=512*512*4 || screen.pitch<screen.w*4 ||
       screen.pixels.size()<size_t(screen.pitch)*screen.h)return;
    std::vector<int64_t> depth(size_t(screen.w)*screen.h);
    for(size_t cell=0;cell<side*side;++cell) {
        const auto frame=placement(&board,cell,seed,autoOrient,rounded_);const auto uvMap=topUv(frame.upward,frame.base);
        const auto& upward=board.faces()[cell];
        const bool marked=std::find(selected.begin(),selected.end(),cell)!=selected.end();
        for(const auto& triangle:triangles_) {
            std::string_view word;
            if(triangle.face>=0) {
                if(frame.known)word=board.rolledDice()[cell].faces[size_t(triangle.face)];
                else if(size_t(triangle.face)==frame.upward)word=upward;
            }
            const bool textured=word=="QU" || (word.size()==1 && word[0]>='A' && word[0]<='Z');
            const auto& texture=word=="QU"?qu:letters;const int index=textured?word[0]-'A':0;
            const auto& diffuse=marked && triangle.face>=0 && size_t(triangle.face)==frame.upward?selectedLetterDiffuse:triangle.diffuse;
            std::array<ProjectedVertex,3> p;std::array<Color,3> colors,highlights{};bool clipped=false;
            for(size_t k=0;k<3;++k) {
                const auto& c=triangle.corners[k];p[k]=project(camera,frame.pose.canonical(c.position),cell,side);clipped|=!valid(p[k]);
                std::array<int,2> uv={c.u,c.v};
                if(triangle.face>=0 && size_t(triangle.face)==frame.upward)uv={uvMap[1]?65536-uv[size_t(uvMap[0])]:uv[size_t(uvMap[0])],uvMap[3]?65536-uv[size_t(uvMap[2])]:uv[size_t(uvMap[2])]};
                // Exact sixths of the normalized atlas, as texel-Q16 numerators.
                // Defer division by six until sampling to preserve precision.
                p[k].u=(index%5*65536+uv[0])*512;p[k].v=(index/5*65536+uv[1])*512;
                if(lighting) {
                    const auto normal=frame.pose.canonical(c.normal);
                    colors[k]=illuminate(normal,diffuse,triangle.emissive);
                    if(gouraud)highlights[k]=highlight(normal,camera.eye(),worldPosition(frame.pose.canonical(c.position),cell,side),triangle.specular,triangle.power);
                }
                else colors[k]={uint8_t(std::lround(diffuse[0]*255)),uint8_t(std::lround(diffuse[1]*255)),uint8_t(std::lround(diffuse[2]*255))};
            }
            if(clipped)continue;
            // Flat polygon fans retain the source face's provoking colour even
            // when ear clipping chooses a different first triangle corner.
            const Color flat=!gouraud && lighting?illuminate(frame.pose.canonical(triangle.flatNormal),diffuse,triangle.emissive):colors[0];
            const Color flatHighlight=!gouraud && lighting?highlight(frame.pose.canonical(triangle.flatNormal),camera.eye(),
                worldPosition(frame.pose.canonical(triangle.flatPosition),cell,side),triangle.specular,triangle.power):Color{0,0,0};
            const int minX=std::max(0,std::min({p[0].x,p[1].x,p[2].x})),maxX=std::min(screen.w-1,std::max({p[0].x,p[1].x,p[2].x}));
            const int minY=std::max(0,std::min({p[0].y,p[1].y,p[2].y})),maxY=std::min(screen.h-1,std::max({p[0].y,p[1].y,p[2].y}));
            for(int y=minY;y<=maxY;++y)for(int x=minX;x<=maxX;++x) {
                const auto w=weights(p,x,y);const int64_t q=w[0]+w[1]+w[2];const size_t pixel=size_t(y)*screen.w+x;
                if(q<=depth[pixel])continue;
                auto mix=[&](int a,int b,int c){return int((w[0]*a+w[1]*b+w[2]*c)/q);};
                const auto& a=colors[0];const auto& b=colors[1];const auto& c=colors[2];
                Color light=flat;
                if(gouraud)light={uint8_t(mix(a.r,b.r,c.r)),uint8_t(mix(a.g,b.g,c.g)),uint8_t(mix(a.b,b.b,c.b))};
                // Convert interpolated numerators to containing texels.
                // Clamp the outer atlas endpoint, without shrinking individual tiles.
                const uint8_t* sample=nullptr;if(textured)sample=texture.pixel(std::min(511,mix(p[0].u,p[1].u,p[2].u)/(6*65536)),std::min(511,mix(p[0].v,p[1].v,p[2].v)/(6*65536)));
                Color shine=flatHighlight;
                if(gouraud){const auto& a=highlights[0];const auto& b=highlights[1];const auto& c=highlights[2];
                    shine={uint8_t(mix(a.r,b.r,c.r)),uint8_t(mix(a.g,b.g,c.g)),uint8_t(mix(a.b,b.b,c.b))};}
                auto channel=[&](unsigned diffuseColor,unsigned reflected,size_t component){
                    const unsigned base=sample?unsigned(sample[component])*diffuseColor/255:diffuseColor;
                    return uint8_t(std::min(255u,base+reflected));
                };
                auto* out=screen.row(y)+x*4;out[0]=channel(light.r,shine.r,0);
                out[1]=channel(light.g,shine.g,1);out[2]=channel(light.b,shine.b,2);
                out[3]=255;depth[pixel]=q;
            }
        }
        if(upward!="QU" && upward.size()!=1){const auto p=cellCenter(camera,board,cell,seed,autoOrient);font::drawText(screen,p.x-int(upward.size())*3,p.y-5,upward,{0,0,190});}
    }
}
} // namespace reluva::boggle
