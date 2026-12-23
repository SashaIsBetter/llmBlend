// Shared OpenCL / C++ ray integrator. Float4 buffers use a fixed stride.
#if defined(LLMB_METAL)
#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace metal::raytracing;
typedef float3 F3;
typedef float4 F4;
#define MAKE float3
struct Intersection {float t,u,v;int id;};
inline Intersection metalCast(primitive_acceleration_structure geometry,float3 o,float3 d,float limit,int shadow){
 Intersection hit={limit,0,0,-1};
 if(limit<=1e-5f)return hit;
 ray r;
 r.origin=o;r.direction=d;r.min_distance=1e-5f;r.max_distance=limit;
 intersector<triangle_data> query;
 query.assume_geometry_type(geometry_type::triangle);
 query.accept_any_intersection(shadow!=0);
 auto result=query.intersect(r,geometry);
 if(result.type==intersection_type::triangle){
   hit.id=int(result.primitive_id)*14;
   hit.t=result.distance;
   hit.u=result.triangle_barycentric_coord.x;
   hit.v=result.triangle_barycentric_coord.y;
 }
 return hit;
}
#define castRay(a,b,c,d,e,f) metalCast(geometry,c,d,e,f)
#elif defined(HARDWARE)
#define F3 float3
#define F4 float4
#define MAKE float3
#define fabs abs
#define fmax max
#define fmin min
#define random01(x) rngStep(state)
#define wiggle(x) jitter(state)
RaytracingAccelerationStructure worldAS : register(t0);
StructuredBuffer<float4> tri : register(t1);
StructuredBuffer<float4> cam : register(t2);
StructuredBuffer<uint> atlas : register(t3);
RWStructuredBuffer<uint> outputImage : register(u0);
float rngStep(inout uint s){
 s^=s<<13;s^=s>>17;s^=s<<5;
 return (float)(s>>8)*5.960464477539063e-8f;
}
float3 jitter(inout uint s){
 float a=rngStep(s);float b=rngStep(s);float c=rngStep(s);
 return float3(a-.5,b-.5,c-.5);
}
struct Intersection {float t,u,v;int id;};
Intersection hardwareCast(float3 o,float3 d,float limit,int shadow){
 Intersection hit={limit,0,0,-1};
 if(limit<=0)return hit;
 RayDesc r={o,0.00001f,d,limit};
 RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
 q.TraceRayInline(worldAS,shadow?RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH:0,255,r);
 while(q.Proceed()){}
 if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT){
   hit.id=q.CommittedPrimitiveIndex()*14;
   hit.t=q.CommittedRayT();
   float2 uv=q.CommittedTriangleBarycentrics();
   hit.u=uv.x;hit.v=uv.y;
 }
 return hit;
}
#define castRay(a,b,c,d,e,f) hardwareCast(c,d,e,f)
#else
#ifdef GPU_BUILD
#pragma OPENCL FP_CONTRACT OFF
#define BUF __global const
typedef float3 F3;
typedef float4 F4;
#define MAKE(x,y,z) ((float3)(x,y,z))
#else
#define BUF const
#define MAKE(x,y,z) F3(x,y,z)
#endif
#endif
inline F3 vecOf(F4 p){return MAKE(p.x,p.y,p.z);}
inline F3 grey(float x){return MAKE(x,x,x);}
inline float clamp1(float v){return fmax(0.f,fmin(1.f,v));}
inline F3 unitVector(F3 a){return a*(1.f/sqrt(fmax(dot(a,a),1e-30f)));}
#ifndef HARDWARE
#ifdef LLMB_METAL
#define RNG_PTR thread uint *
#else
#define RNG_PTR uint *
#endif
inline float random01(RNG_PTR s){
 *s^=*s<<13;*s^=*s>>17;*s^=*s<<5;
 return (float)(*s>>8)*5.960464477539063e-8f;
}
inline F3 wiggle(RNG_PTR state){
 float a=random01(state);float b=random01(state);float c=random01(state);
 return MAKE(a-.5f,b-.5f,c-.5f);
}
#ifndef LLMB_METAL
typedef struct {float t,u,v;int id;} Intersection;
inline Intersection castRay(BUF F4 *nodes,BUF F4 *tri,F3 origin,F3 dir,float limit,int shadow){
 Intersection hit={limit,0,0,-1};
 int current=0;
 while(current>=0){
 int n=current*3;
 current=(int)nodes[n+2].z;
 F4 a=nodes[n],b=nodes[n+1];
 F3 lo=vecOf(a),hi=vecOf(b);
 float left=0.f,right=hit.t;
 for(int k=0;k<3;k++){
 if(fabs(dir[k])<1e-12f){if(origin[k]<lo[k]||origin[k]>hi[k])right=-1.f;continue;}
 float x=(lo[k]-origin[k])/dir[k],y=(hi[k]-origin[k])/dir[k];
 left=fmax(left,fmin(x,y));right=fmin(right,fmax(x,y));
 }
 if(right<left)continue;
 if(a.w>=0){current=(int)a.w;continue;}
 F4 range=nodes[n+2];
 for(int j=(int)range.x;j<(int)range.y;j++){
 int i=j*14;F3 u=vecOf(tri[i+1]),v=vecOf(tri[i+2]);
 F3 p=cross(dir,v);float d=dot(p,u);if(fabs(d)<1e-12f)continue;
 F3 s=origin-vecOf(tri[i]);float x=dot(s,p)/d;if(x<0||x>1)continue;
 F3 q=cross(s,u);float y=dot(dir,q)/d;if(y<0||x+y>1)continue;
 float t=dot(v,q)/d;
 if(t>1e-5f&&t<hit.t){
 hit.t=t;hit.id=i;hit.u=x;hit.v=y;if(shadow)return hit;
 }
 }
 }
 return hit;
}
#endif
#endif
inline F3 skyRay(F3 d){
 float z=d[2]*.5f+.5f;
 return MAKE(.08f,.095f,.14f)+MAKE(.62f,.72f,.85f)*(z*z);
}
inline float fifth(float x){return x*x*x*x*x;}
#ifdef HARDWARE
uint pixelRay(uint index){
#elif defined(LLMB_METAL)
inline uint pixelRay(primitive_acceleration_structure geometry,device const F4 *tri,device const F4 *cam,device const uint *atlas,uint index){
#else
inline uint pixelRay(BUF F4 *nodes,BUF F4 *tri,BUF F4 *cam,BUF uint *atlas,uint index){
#endif
 F4 size=cam[0],lens=cam[4],opts=cam[5];
 int w=(int)size.x,h=(int)size.y,x=index%w,y=index/w;
 int pass=(int)opts.x;
 float zoom=cam[1].w,scale=cam[2].w;
 uint state=(index+1u)*2654435761u^((uint)opts.y+17u)*2246822519u;
 if(state==0)state=119u;
 F3 forward=vecOf(cam[1]),right=vecOf(cam[2]),up=vecOf(cam[3]),sum=grey(0);
 for(int sampleIndex=0;sampleIndex<(int)size.z;sampleIndex++){
 float dx=x+random01(&state)-w*.5f;float dy=h*.5f-y-random01(&state);
 F3 screen=right*dx+up*dy;
 F3 origin=grey(0),dir=unitVector(forward+screen*zoom);
 if(lens.x>0){origin=screen*(lens.x*scale/w);dir=forward;}
 else if(lens.y>0){
 float r=sqrt(random01(&state))*lens.y*scale,angle=random01(&state)*6.2831853f;
 origin=(right*cos(angle)+up*sin(angle))*r;
 dir=unitVector(dir*(lens.z*scale/dot(dir,forward))-origin);}
 F3 weight=grey(1);
 for(int bounce=0;bounce<=(int)size.w;bounce++){
 Intersection hit=castRay(nodes,tri,origin,dir,1e25f,0);
 if(opts.w>0 && pass==0){
   int vo=(int)opts.w;
   F4 grid=cam[vo],dims=cam[vo+1];
   float cell=grid.w;
   F3 localPos=origin-vecOf(grid);
   float nearT=0.f,farT=hit.t;
   F3 bound=vecOf(dims)*cell;
   for(int axis=0;axis<3;axis++){
     float inv=1.f/(fabs(dir[axis])<1e-10f?1e-10f:dir[axis]);
     float ta=-localPos[axis]*inv,tb=(bound[axis]-localPos[axis])*inv;
     nearT=fmax(nearT,fmin(ta,tb));farT=fmin(farT,fmax(ta,tb));
   }
   if(nearT<farT){
     float stepLen=cell*.65f;
     float offset=random01(&state);
     for(int st=0;st<520;st++){
       float startT=nearT+st*stepLen;
       if(startT>=farT)break;
       float ds=fmin(farT-startT,stepLen);
       F3 pt=(localPos+dir*(startT+ds*offset))/cell;
       pt=pt-grey(.5f);
       int ix=(int)floor(pt[0]),iy=(int)floor(pt[1]),iz=(int)floor(pt[2]);
       float smoke=0,heat=0;
       for(int bz=0;bz<2;bz++)for(int by=0;by<2;by++)for(int bx=0;bx<2;bx++){
         int X=ix+bx,Y=iy+by,Z=iz+bz;
         if(X<0||Y<0||Z<0||X>=dims.x||Y>=dims.y||Z>=dims.z)continue;
         F4 voxel=cam[vo+3+X+(int)dims.x*(Y+(int)dims.y*Z)];
         float q=(1.f-fabs(pt[0]-X))*(1.f-fabs(pt[1]-Y))*(1.f-fabs(pt[2]-Z));
         smoke+=voxel.x*q;heat+=voxel.y*q;
       }
       float opacity=1.f-exp(-smoke*dims.w*ds/scale);
       float glow=fmax(0.f,heat-.6f)*heat*cam[vo+2].x*ds/scale;
       F3 fire=MAKE(1.f,clamp1(heat*.12f),clamp1(heat*.05f)*clamp1(heat*.05f));
       sum+=weight*(MAKE(.16f,.18f,.21f)*opacity+fire*glow);
       weight=weight*(1.f-opacity);
     }
   }
 }
 if(hit.id<0){
 if(pass==0)sum+=weight*(bounce?skyRay(dir):MAKE(.011f,.017f,.029f)*(1.5f-.95f*y/h));break;
 }
 int i=hit.id;float a=1-hit.u-hit.v,b=hit.u,c=hit.v;
 F3 p=origin+dir*hit.t;
 F3 n=unitVector(vecOf(tri[i+3])*a+vecOf(tri[i+4])*b+vecOf(tri[i+5])*c);
 F3 face=vecOf(tri[i+12]);
 int entering=dot(face,dir)<0;
 if(dot(n,dir)>0)n=-n;if(dot(face,dir)>0)face=-face;
 F3 color=vecOf(tri[i+6])*a+vecOf(tri[i+7])*b+vecOf(tri[i+8])*c;
 int texSize=(int)tri[i+12].w;
 if(texSize>0){
 F3 uv=vecOf(tri[i+9])*a+vecOf(tri[i+10])*b+vecOf(tri[i+11])*c;
 int tx=(int)fmin((float)texSize-1,clamp1(uv[0])*texSize);
 int ty=(int)fmin((float)texSize-1,clamp1(1-uv[1])*texSize);
 uint pixel=atlas[(int)tri[i+13].w+ty*texSize+tx];
 F3 coat=MAKE((float)((pixel>>16)&255u),(float)((pixel>>8)&255u),(float)(pixel&255u))*(1.f/255);
 color+=(coat-color)*((float)(pixel>>24)/255.f);
 }
 float rough=fmax(.06f,tri[i+6].w*a+tri[i+7].w*b+tri[i+8].w*c);
 float metal=tri[i+9].w*a+tri[i+10].w*b+tri[i+11].w*c;
 float emission=tri[i].w*a+tri[i+1].w*b+tri[i+2].w*c;
 F3 base=color*color;
 float textureKind=tri[i+3].w;
 if(textureKind>0){
 F3 world=p/scale+vecOf(cam[6]);
 if(textureKind==1 && fmod(fabs(floor(world[0]*3)+floor(world[1]*3)+floor(world[2]*3)),2.f)>0)base=base*.2f;
 if(textureKind==2)base=base*(.6f+.4f*cos(world[2]*80));
 }
 if(pass){
 if(pass==1)sum+=(n+grey(1))*.5f;
 if(pass==2)sum+=grey(1.f/(1+hit.t/scale*.1f));
 if(pass==3)sum+=vecOf(tri[i+13]);
 if(pass==4)sum+=color;if(pass==5)sum+=grey(rough);if(pass==6)sum+=grey(metal);if(pass==7)sum+=base*emission;
 break;
 }
 // Sample a smooth dielectric interface against air. Use the geometric
 // normal if interpolation would send a ray to the wrong side.
 float transmission=tri[i+4].w;
 if(transmission>0 && random01(&state)<transmission){
   float ior=tri[i+5].w,eta=entering?1.f/ior:ior;
   F3 normal=n;
   float cosine=clamp1(-dot(normal,dir));
   float k=1.f-eta*eta*(1.f-cosine*cosine);
   F3 refr=dir*eta+normal*(eta*cosine-sqrt(fmax(0.f,k)));
   F3 refl=dir+normal*(2.f*cosine);
   if(dot(refl,face)<=0 || (k>=0 && dot(refr,face)>=0)){
     cosine=clamp1(-dot(face,dir));
     k=1.f-eta*eta*(1.f-cosine*cosine);
     refr=dir*eta+face*(eta*cosine-sqrt(fmax(0.f,k)));
     refl=dir+face*(2.f*cosine);
   }
   float r=(1.f-ior)/(1.f+ior);
   float F=r*r+(1.f-r*r)*fifth(1.f-(entering?cosine:sqrt(fmax(0.f,k))));
   int reflectRay=k<0 || random01(&state)<F;
   if(!reflectRay && entering) weight=weight*color;
   origin=p+face*(reflectRay?.0001f:-.0001f);
   dir=unitVector(reflectRay?refl:refr);
   if(bounce==(int)size.w)sum+=weight*skyRay(dir);
   continue;
 }
 F3 diffuse=base*(1-metal),f0=grey(.04f)*(1-metal)+base*metal;
 float nv=clamp1(dot(n,-dir)),alpha=rough*rough;
 origin=p+face*.0001f;
 F3 light=base*emission+diffuse*.085f;
 for(int l=0;l<(int)opts.z;l++){
 F4 lamp=cam[6+l*3],aim=cam[7+l*3],power=cam[8+l*3];
 F3 L=-vecOf(aim);
 float dist=1e25f,atten=1;
 if(lamp.w==0){L=unitVector(L+wiggle(&state)*aim.w);}
 else{
 F3 offset=wiggle(&state)*(2*aim.w);
 if(lamp.w==3)offset-=L*dot(offset,L);
 L=vecOf(lamp)+offset-p;
 dist=sqrt(dot(L,L));if(dist<.0001f)continue;L=L/dist;
 atten=scale*scale/(dist*dist);
 if(lamp.w==2)atten*=clamp1((dot(-L,vecOf(aim))-power.w)/fmax(.0001f,1-power.w));
 if(lamp.w==3)atten*=clamp1(dot(-L,vecOf(aim)));
 }
 float nl=clamp1(dot(n,L));if(nl<=0||atten<=0)continue;
 if(castRay(nodes,tri,origin,L,dist-.0001f,1).id>=0)continue;
 F3 H=unitVector(L-dir);
 float nh=clamp1(dot(n,H)),vh=clamp1(dot(-dir,H));
 float den=nh*nh*(alpha*alpha-1)+1,k=(rough+1)*(rough+1)/8;
 F3 fresnel=f0+(grey(1)-f0)*fifth(1-vh);
 F3 spec=fresnel*(alpha*alpha/(4*den*den*(nv*(1-k)+k)*(nl*(1-k)+k)));
 light+=vecOf(power)*(diffuse+spec)*(nl*atten);
 }
 sum+=weight*light;
 F3 refl=dir+n*(2*nv),fresnel=f0+(grey(1)-f0)*fifth(1-nv);
 if(bounce==(int)size.w){sum+=weight*(fresnel*skyRay(refl)*.74f+diffuse*skyRay(n)*.25f);break;}
 float chance=.25f+.65f*metal;
 if(random01(&state)<chance){weight=weight*fresnel/chance;dir=unitVector(refl+wiggle(&state)*alpha);}
 else{weight=weight*diffuse*(.48f/(1-chance));dir=unitVector(n+unitVector(wiggle(&state)));}
 if(dot(dir,n)<=0)break;
 }
 }
 uint rgba=0xff000000u;
 for(int k=0;k<3;k++){
 float v=sum[k]/size.z;
 if(!pass){v*=lens.w;v=sqrt(clamp1(v*(1.5f*v+.22f)/(v*(1.46f*v+.65f)+.17f)));}
 rgba|=((uint)(clamp1(v)*255+.5f))<<(16-8*k);
 }
 return rgba;
}
#ifdef LLMB_METAL
kernel void traceMetal(primitive_acceleration_structure geometry [[buffer(0)]],
 device const float4 *tri [[buffer(1)]],device const float4 *cam [[buffer(2)]],
 device const uint *atlas [[buffer(3)]],device uint *pixels [[buffer(4)]],
 uint2 gid [[thread_position_in_grid]]){
 if(gid.x>=uint(cam[0].x)||gid.y>=uint(cam[0].y))return;
 uint index=gid.y*uint(cam[0].x)+gid.x;
 pixels[index]=pixelRay(geometry,tri,cam,atlas,index);
}
#elif defined(GPU_BUILD)
__kernel void rayImage(BUF F4 *nodes,BUF F4 *tri,BUF F4 *cam,BUF uint *atlas,__global uint *output){
 uint index=get_global_id(0);
 if(index>=(uint)cam[0].x*(uint)cam[0].y)return;
 output[index]=pixelRay(nodes,tri,cam,atlas,index);
}
#endif
#ifdef HARDWARE
[numthreads(8,8,1)]
void main(uint3 gid:SV_DispatchThreadID){
 if(gid.x<cam[0].x&&gid.y<cam[0].y){
 uint i=gid.y*(uint)cam[0].x+gid.x;
 outputImage[i]=pixelRay(i);
 }
}
#endif
#undef BUF
#undef MAKE


