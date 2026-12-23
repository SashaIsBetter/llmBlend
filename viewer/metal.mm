#import <Metal/Metal.h>
#include "window.h"

namespace {
const char *studio=R"MSL(
#include <metal_stdlib>
using namespace metal;
struct Vertex {float4 pos,base,props;};
struct Uniform {float4x4 camera,world;float4 sun,eye;};
struct VertexOut {
 float4 position [[position]];
 float3 p,color,edge;
 float4 mat;
};
vertex VertexOut projectScene(uint i [[vertex_id]],device const Vertex *vertices [[buffer(0)]],
                               constant Uniform &u [[buffer(1)]]){
 Vertex v=vertices[i];VertexOut result;
 float4 pos=u.world*v.pos;
 result.p=pos.xyz;result.color=v.base.xyz;result.mat=v.props;
 result.edge=float3(0);result.edge[i%3]=1;
 result.position=u.camera*pos;
 result.position.z=(result.position.z+result.position.w)*.5f;
 return result;
}
fragment float4 shadeScene(VertexOut in [[stage_in]],constant Uniform &u [[buffer(1)]]){
 float3 n=normalize(cross(dfdx(in.p),dfdy(in.p)));
 float3 v=normalize(u.eye.xyz-in.p);
 if(dot(n,v)<0)n=-n;
 float3 l=normalize(u.sun.xyz),r=reflect(-v,n);
 float m=in.mat.x,rough=in.mat.y;
 float3 c=in.color*in.color;
 if(in.mat.w==1)c*=mix(1.f,.2f,fmod(abs(dot(floor(in.p*3),float3(1))),2.f));
 if(in.mat.w==2)c*=.6f+.4f*cos(80*in.p.z);
 float spec=pow(max(dot(normalize(l+v),n),0.f),mix(150.f,4.f,rough*rough));
 float sky=.16f+.45f*(r.z*.5f+.5f)+1.25f*smoothstep(.72f,.99f,r.z);
 float3 col=c*(.14f+in.mat.z+max(0.f,dot(n,l))*length(u.sun.xyz)*(1.f-.72f*m))
             +mix(float3(.04f),c,m)*(sky+spec*2.5f);
 col=sqrt(saturate(col*(1.5f*col+.22f)/(col*(1.46f*col+.65f)+.17f)));
 if(fmod(u.sun.w,2.f)>.5f)col=mix(col,float3(1,.52,.16),.32f);
 float3 d=smoothstep(float3(0),1.15f*fwidth(in.edge),in.edge);
 if(u.sun.w>1.5f)col=mix(float3(.42,.91,.89),col*.42f,min(d.x,min(d.y,d.z)));
 return float4(col,1);
}
)MSL";

struct Vertex {float pos[4],base[4],props[4];};
struct Uniform {float camera[16],world[16],sun[4],eye[4];};
struct Renderer {
 id<MTLDevice> device=MTLCreateSystemDefaultDevice();
 id<MTLCommandQueue> queue=[device newCommandQueue];
 id<MTLRenderPipelineState> pipeline;
 id<MTLDepthStencilState> depthTest;
 id<MTLBuffer> vertices=nil;
 id<MTLTexture> color=nil,depth=nil;
 int generation=-1;
 Renderer(){
   check(queue!=nil,"Metal device unavailable");
   NSError *err=nil;
   auto library=[device newLibraryWithSource:[NSString stringWithUTF8String:studio] options:nil error:&err];
   check(library!=nil,QString::fromNSString(err.localizedDescription ?: @"Viewport shader error"));
   auto desc=[MTLRenderPipelineDescriptor new];
   desc.vertexFunction=[library newFunctionWithName:@"projectScene"];
   desc.fragmentFunction=[library newFunctionWithName:@"shadeScene"];
   desc.colorAttachments[0].pixelFormat=MTLPixelFormatBGRA8Unorm;
   desc.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
   pipeline=[device newRenderPipelineStateWithDescriptor:desc error:&err];
   check(pipeline!=nil,QString::fromNSString(err.localizedDescription ?: @"Viewport pipeline error"));
   auto test=[MTLDepthStencilDescriptor new];test.depthCompareFunction=MTLCompareFunctionLess;
   test.depthWriteEnabled=YES;depthTest=[device newDepthStencilStateWithDescriptor:test];
 }
 void upload(View &w){
   size_t count=0;
   for(const auto&m:w.scene.meshes)count+=m.indices.size();
   vertices=[device newBufferWithLength:std::max(size_t(1),count)*sizeof(Vertex) options:MTLResourceStorageModeShared];
   check(vertices!=nil,"Viewport vertex allocation failed");
   auto dst=static_cast<Vertex*>(vertices.contents);
   for(const auto&m:w.scene.meshes){
     bool gas=!w.plume.empty()&&m.id==w.scene.gas["id"].toString();
     for(int j=0;j<m.indices.size();++j){
       auto idx=m.indices[j];
       V p=m.points[idx];
       auto uv=m.corners.empty()?manifold::vec2{}:m.corners[j];
       auto material=gas?w.plume[idx/4]:m.shader.base;
       if(!m.shader.code.empty()){
         int a=j-j%3;V p0=m.points[m.indices[a]];
         auto normal=cross(m.points[m.indices[a+1]]-p0,m.points[m.indices[a+2]]-p0).normalized();
         material=m.shader.eval(p,normal,V(uv.x,uv.y,0));
       }
       V c=m.sampleColor(uv,material.color);
       *dst++={{p.x(),p.y(),p.z(),1},{c.x(),c.y(),c.z(),1},
         {material.metal,material.rough,material.emission,m.texture=="checker"?1.f:m.texture=="bands"?2.f:0.f}};
     }
   }
   generation=w.generation;
 }
 QImage draw(View &w){
   if(generation!=w.generation)upload(w);
   auto ratio=w.devicePixelRatio();
   NSUInteger x=std::max(1,qRound(w.width()*ratio)),y=std::max(1,qRound(w.height()*ratio));
   if(!color||color.width!=x||color.height!=y){
     auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:x height:y mipmapped:NO];
     desc.usage=MTLTextureUsageRenderTarget;desc.storageMode=MTLStorageModeShared;
     color=[device newTextureWithDescriptor:desc];
     desc.pixelFormat=MTLPixelFormatDepth32Float;desc.storageMode=MTLStorageModePrivate;
     depth=[device newTextureWithDescriptor:desc];
     check(color!=nil&&depth!=nil,"Metal viewport allocation failed");
   }
   auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
   pass.colorAttachments[0].texture=color;
   pass.colorAttachments[0].loadAction=MTLLoadActionClear;
   pass.colorAttachments[0].storeAction=MTLStoreActionStore;
   pass.colorAttachments[0].clearColor=MTLClearColorMake(.12,.16,.21,1);
   pass.depthAttachment.texture=depth;
   pass.depthAttachment.loadAction=MTLLoadActionClear;
   pass.depthAttachment.clearDepth=1;
   pass.depthAttachment.storeAction=MTLStoreActionDontCare;
   auto commands=[queue commandBuffer];
   auto encoder=[commands renderCommandEncoderWithDescriptor:pass];
   [encoder setRenderPipelineState:pipeline];
   [encoder setDepthStencilState:depthTest];
   [encoder setVertexBuffer:vertices offset:0 atIndex:0];
   NSUInteger first=0;
   Uniform u{};
   memcpy(u.camera,w.camera().constData(),64);
   for(int k=0;k<3;k++){u.sun[k]=w.scene.light[k]*std::max(.0001f,w.scene.power);u.eye[k]=w.scene.eye[k];}
   for(const auto&m:w.scene.meshes){
     if(m.indices.empty())continue;
     memcpy(u.world,m.world.constData(),64);
     u.sun[3]=(w.selected==m.id)+2*w.wire;
     [encoder setVertexBytes:&u length:sizeof(u) atIndex:1];
     [encoder setFragmentBytes:&u length:sizeof(u) atIndex:1];
     [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:m.indices.size()];
     first+=m.indices.size();
   }
   [encoder endEncoding];[commands commit];[commands waitUntilCompleted];
   check(commands.status==MTLCommandBufferStatusCompleted,"Metal viewport command failed");
   QImage result(int(x),int(y),QImage::Format_RGB32);
   check(!result.isNull(),"Viewport image allocation failed");
   [color getBytes:result.bits() bytesPerRow:result.bytesPerLine() fromRegion:MTLRegionMake2D(0,0,x,y) mipmapLevel:0];
   result.setDevicePixelRatio(ratio);return result;
 }
};
}
QImage View::grab(){
 @autoreleasepool {
   static Renderer renderer;
   return renderer.draw(*this);
 }
}
void View::paintEvent(QPaintEvent*){
 QPainter painter(this);
 try{ painter.drawImage(QPoint(),grab()); }
 catch(const std::exception&e){painter.fillRect(QRect(QPoint(),size()),Qt::black);painter.setPen(Qt::white);painter.drawText(15,35,QString::fromUtf8(e.what()));}
}
