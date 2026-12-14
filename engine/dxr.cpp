#include "model.h"
#include "rayhost.h"
#ifdef _WIN32
#include <d3d12.h>
#include <dxgi1_6.h>
#include <windows.h>
#include <wrl/client.h>
namespace ray {
using Microsoft::WRL::ComPtr;
namespace {
void ok(HRESULT h) {
  check(SUCCEEDED(h), "DXR error 0x" + QString::number(unsigned(h), 16));
}
using Resource = ComPtr<ID3D12Resource>;
struct Device {
  ComPtr<ID3D12Device5> dev;
  ComPtr<ID3D12RootSignature> root;
  ComPtr<ID3D12PipelineState> shader;
  QString name;
  Device() {
    ComPtr<IDXGIFactory6> factory;
    ok(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    for (UINT i = 0;; i++) {
      ComPtr<IDXGIAdapter1> adapter;
      if (FAILED(factory->EnumAdapterByGpuPreference(
              i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter))))
        break;
      DXGI_ADAPTER_DESC1 d{};
      adapter->GetDesc1(&d);
      if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
        continue;
      if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0,
                                   IID_PPV_ARGS(&dev))))
        continue;
      D3D12_FEATURE_DATA_D3D12_OPTIONS5 caps{};
      if (SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,
                                             &caps, sizeof(caps))) &&
          caps.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1) {
        name = QString::fromWCharArray(d.Description);
        break;
      }
      dev.Reset();
    }
    check(dev.Get(), "DXR 1.1 hardware unavailable");
    D3D12_ROOT_PARAMETER params[5] = {};
    for (int i = 0; i < 5; i++) {
      params[i].ParameterType =
          i < 4 ? D3D12_ROOT_PARAMETER_TYPE_SRV : D3D12_ROOT_PARAMETER_TYPE_UAV;
      params[i].Descriptor.ShaderRegister = i % 4;
    }
    D3D12_ROOT_SIGNATURE_DESC desc{5, params};
    ComPtr<ID3DBlob> blob;
    ok(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob,
                                   nullptr));
    ok(dev->CreateRootSignature(0, blob->GetBufferPointer(),
                                blob->GetBufferSize(), IID_PPV_ARGS(&root)));
    QFile f(QCoreApplication::applicationDirPath() + "/trace.dxil");
    check(f.open(QIODevice::ReadOnly), "missing trace.dxil");
    auto bytes = f.readAll();
    D3D12_COMPUTE_PIPELINE_STATE_DESC p{};
    p.pRootSignature = root.Get();
    p.CS = {bytes.constData(), size_t(bytes.size())};
    ok(dev->CreateComputePipelineState(&p, IID_PPV_ARGS(&shader)));
  }
  Resource buffer(UINT64 size, D3D12_HEAP_TYPE type,
                  D3D12_RESOURCE_STATES state, const void *src = nullptr) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = type;
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = d.MipLevels = d.DepthOrArraySize = d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (type == D3D12_HEAP_TYPE_DEFAULT)
      d.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    Resource r;
    ok(dev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d, state,
                                    nullptr, IID_PPV_ARGS(&r)));
    if (src) {
      void *p;
      ok(r->Map(0, nullptr, &p));
      memcpy(p, src, size);
      r->Unmap(0, nullptr);
    }
    return r;
  }
  template <class C> Resource upload(const C &v) {
    return buffer(v.size() * sizeof(v[0]), D3D12_HEAP_TYPE_UPLOAD,
                  D3D12_RESOURCE_STATE_GENERIC_READ, v.data());
  }
  void trace(const Buffer &tri, const Buffer &cam,
             const QVector<unsigned> &atlas, unsigned *out) {
    ComPtr<ID3D12CommandQueue> queue;
    D3D12_COMMAND_QUEUE_DESC q{};
    ok(dev->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)));
    ComPtr<ID3D12CommandAllocator> alloc;
    ok(dev->CreateCommandAllocator(q.Type, IID_PPV_ARGS(&alloc)));
    ComPtr<ID3D12GraphicsCommandList4> cmd;
    ok(dev->CreateCommandList(0, q.Type, alloc.Get(), shader.Get(),
                              IID_PPV_ARGS(&cmd)));
    Buffer vertices;
    vertices.reserve(tri.size() / 14 * 3);
    for (size_t j = 0; j < tri.size(); j += 14) {
      auto a = tri[j];
      vertices.push_back(a);
      for (int k = 1; k <= 2; k++) {
        auto b = tri[j + k];
        vertices.push_back({a.x + b.x, a.y + b.y, a.z + b.z, 0});
      }
    }
    auto vb = upload(vertices), tb = upload(tri), cb = upload(cam),
         ab = upload(atlas);
    D3D12_RAYTRACING_GEOMETRY_DESC geo{};
    geo.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    geo.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
    geo.Triangles.VertexCount = UINT(vertices.size());
    geo.Triangles.VertexBuffer = {vb->GetGPUVirtualAddress(), sizeof(F4)};
    std::vector<Resource> keep;
    auto build = [&](bool top, UINT64 addr) {
      D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
      auto &i = b.Inputs;
      i.Type = top ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL
                   : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
      i.NumDescs = 1;
      i.Flags =
          D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
      if (top)
        i.InstanceDescs = addr;
      else
        i.pGeometryDescs = &geo;
      D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
      dev->GetRaytracingAccelerationStructurePrebuildInfo(&i, &info);
      auto dest =
          buffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
                 D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
      auto scratch =
          buffer(info.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
                 D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
      b.DestAccelerationStructureData = dest->GetGPUVirtualAddress();
      b.ScratchAccelerationStructureData = scratch->GetGPUVirtualAddress();
      cmd->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
      D3D12_RESOURCE_BARRIER barrier{};
      barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
      barrier.UAV.pResource = dest.Get();
      cmd->ResourceBarrier(1, &barrier);
      keep.push_back(dest);
      keep.push_back(scratch);
      return b.DestAccelerationStructureData;
    };
    D3D12_RAYTRACING_INSTANCE_DESC inst{};
    inst.Transform[0][0] = inst.Transform[1][1] = inst.Transform[2][2] = 1;
    inst.InstanceMask = 255;
    inst.AccelerationStructure = build(false, 0);
    auto ib = buffer(sizeof(inst), D3D12_HEAP_TYPE_UPLOAD,
                     D3D12_RESOURCE_STATE_GENERIC_READ, &inst);
    auto top = build(true, ib->GetGPUVirtualAddress());
    UINT w = UINT(cam[0].x), h = UINT(cam[0].y);
    UINT64 bytes = w * h * 4;
    auto dst = buffer(bytes, D3D12_HEAP_TYPE_DEFAULT,
                      D3D12_RESOURCE_STATE_UNORDERED_ACCESS),
         read = buffer(bytes, D3D12_HEAP_TYPE_READBACK,
                       D3D12_RESOURCE_STATE_COPY_DEST);
    cmd->SetComputeRootSignature(root.Get());
    cmd->SetComputeRootShaderResourceView(0, top);
    cmd->SetComputeRootShaderResourceView(1, tb->GetGPUVirtualAddress());
    cmd->SetComputeRootShaderResourceView(2, cb->GetGPUVirtualAddress());
    cmd->SetComputeRootShaderResourceView(3, ab->GetGPUVirtualAddress());
    cmd->SetComputeRootUnorderedAccessView(4, dst->GetGPUVirtualAddress());
    cmd->Dispatch((w + 7) / 8, (h + 7) / 8, 1);
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Transition = {dst.Get(), 0, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                          D3D12_RESOURCE_STATE_COPY_SOURCE};
    cmd->ResourceBarrier(1, &barrier);
    cmd->CopyResource(read.Get(), dst.Get());
    ok(cmd->Close());
    ComPtr<ID3D12Fence> fence;
    ok(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    ID3D12CommandList *lists[] = {cmd.Get()};
    queue->ExecuteCommandLists(1, lists);
    ok(queue->Signal(fence.Get(), 1));
    ok(fence->SetEventOnCompletion(1, nullptr));
    ok(dev->GetDeviceRemovedReason());
    void *p;
    ok(read->Map(0, nullptr, &p));
    memcpy(out, p, bytes);
    read->Unmap(0, nullptr);
  }
};
Device &hardware() {
  static Device d;
  return d;
}
} // namespace
J dxrDevice() {
  return {{"device", hardware().name},
          {"api", "DirectX Raytracing 1.1"},
          {"backend", "dxr"},
          {"hardware", true}};
}
void dxr(const Buffer &t, const Buffer &c, const QVector<unsigned> &a,
         unsigned *p) {
  hardware().trace(t, c, a, p);
}
} // namespace ray
#else
namespace ray {
J dxrDevice() { throw std::runtime_error("DXR requires Windows"); }
void dxr(const Buffer &, const Buffer &, const QVector<unsigned> &,
         unsigned *) {
  dxrDevice();
}
} // namespace ray
#endif
