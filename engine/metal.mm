#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "rayhost.h"
#include "raysource.h"

namespace ray {
namespace {
QString message(NSString *label, NSError *error) {
  return QString::fromNSString(label) + " " +
         QString::fromNSString(error.localizedDescription ?: @"");
}
struct MetalContext {
  id<MTLDevice> device;
  id<MTLCommandQueue> queue;
  id<MTLComputePipelineState> pipeline;
  bool accelerated = false;

  MetalContext() {
    device = MTLCreateSystemDefaultDevice();
    check(device != nil && device.supportsRaytracing, "Metal ray tracing unavailable");
    if (@available(macOS 14.0, *))
      accelerated = [device supportsFamily:MTLGPUFamilyApple9];
    queue = [device newCommandQueue];
    check(queue != nil, "Metal queue unavailable");
    NSError *err = nil;
    MTLCompileOptions *options = [MTLCompileOptions new];
    options.fastMathEnabled = NO;
    options.languageVersion = MTLLanguageVersion2_3;
    id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:metalSource]
                                              options:options error:&err];
    check(library != nil, message(@"Metal shader compilation failed",err));
    id<MTLFunction> function = [library newFunctionWithName:@"traceMetal"];
    check(function != nil, "Missing traceMetal kernel");
    pipeline = [device newComputePipelineStateWithFunction:function error:&err];
    check(pipeline != nil, message(@"Metal pipeline creation failed",err));
  }

  template<class C> id<MTLBuffer> upload(const C &data) {
    auto buffer = [device newBufferWithBytes:data.data()
                                     length:data.size()*sizeof(data[0])
                                    options:MTLResourceStorageModeShared];
    check(buffer != nil, "Metal upload allocation failed");
    return buffer;
  }

  void trace(const Buffer &tri, const Buffer &cam, const QVector<unsigned>&atlas,unsigned *pixels) {
    static_assert(sizeof(F4)==16);
    Buffer vertices;
    vertices.reserve(tri.size()/14*3);
    for(size_t i=0;i<tri.size();i+=14){
      F4 a=tri[i];
      vertices.push_back(a);
      for(int j=1;j<=2;j++){
        F4 b=tri[i+j];
        vertices.push_back({a.x+b.x,a.y+b.y,a.z+b.z,0});
      }
    }
    auto geometry=[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
    geometry.vertexBuffer=upload(vertices);
    geometry.vertexStride=sizeof(F4);
    geometry.triangleCount=vertices.size()/3;
    geometry.opaque=YES;
    auto desc=[MTLPrimitiveAccelerationStructureDescriptor descriptor];
    desc.geometryDescriptors=@[geometry];
    auto sizes=[device accelerationStructureSizesWithDescriptor:desc];
    auto structure=[device newAccelerationStructureWithSize:sizes.accelerationStructureSize];
    auto scratch=[device newBufferWithLength:std::max<NSUInteger>(256,sizes.buildScratchBufferSize)
                                     options:MTLResourceStorageModePrivate];
    check(structure!=nil && scratch!=nil,"Metal acceleration structure allocation failed");
    auto commands=[queue commandBuffer];
    auto build=[commands accelerationStructureCommandEncoder];
    check(build!=nil,"Metal build encoder unavailable");
    [build buildAccelerationStructure:structure descriptor:desc scratchBuffer:scratch scratchBufferOffset:0];
    [build endEncoding];
    NSUInteger width=NSUInteger(cam[0].x),height=NSUInteger(cam[0].y);
    NSUInteger bytes=width*height*sizeof(unsigned);
    auto output=[device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
    check(output!=nil,"Metal output allocation failed");
    auto shader=[commands computeCommandEncoder];
    check(shader!=nil,"Metal compute encoder unavailable");
    [shader setComputePipelineState:pipeline];
    [shader setAccelerationStructure:structure atBufferIndex:0];
    [shader setBuffer:upload(tri) offset:0 atIndex:1];
    [shader setBuffer:upload(cam) offset:0 atIndex:2];
    [shader setBuffer:upload(atlas) offset:0 atIndex:3];
    [shader setBuffer:output offset:0 atIndex:4];
    [shader dispatchThreadgroups:MTLSizeMake((width+7)/8,(height+7)/8,1)
          threadsPerThreadgroup:MTLSizeMake(8,8,1)];
    [shader endEncoding];
    [commands commit];
    [commands waitUntilCompleted];
    check(commands.status==MTLCommandBufferStatusCompleted,message(@"Metal trace failed",commands.error));
    memcpy(pixels,output.contents,bytes);
  }
};
MetalContext &context(){ static MetalContext ctx; return ctx; }
}
J metalDevice(){
  @autoreleasepool {
    auto &ctx=context();
    return {{"backend","metal"},{"api","Metal ray tracing"},{"hardware",ctx.accelerated},
            {"device",QString::fromNSString(ctx.device.name)},{"precision","float32"},
            {"registry_id",QString::number(ctx.device.registryID)},
            {"max_buffer_bytes",double(ctx.device.maxBufferLength)}};
  }
}
void metalTrace(const Buffer&t,const Buffer&c,const QVector<unsigned>&a,unsigned*p){
  @autoreleasepool {context().trace(t,c,a,p);}
}
}
