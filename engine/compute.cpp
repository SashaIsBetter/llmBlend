#include "model.h"
#include "rayhost.h"
#include "raysource.h"
#ifdef _WIN32
#include <windows.h>
#endif
namespace {
using H = void *;
struct Compute {
  QLibrary lib;
  H device = nullptr, ctx = nullptr, q = nullptr, prog = nullptr,
    kernel = nullptr;
  QString name;
  template <class R, class... Args> R call(const char *fn, Args... a) {
    auto proc = reinterpret_cast<R (*)(Args...)>(lib.resolve(fn));
    check(proc, "missing OpenCL function");
    return proc(a...);
  }
  template <class... Args> void run(const char *fn, Args... a) {
    int err = call<int>(fn, a...);
    check(!err, QString("%1 failed %2").arg(fn).arg(err));
  }
  void init(bool image = false, bool gas = false, bool liquid = false) {
    if (kernel)
      return;
#ifdef _WIN32
    wchar_t root[MAX_PATH];
    GetSystemDirectoryW(root, MAX_PATH);
    lib.setFileName(QString::fromWCharArray(root) + "/OpenCL.dll");
#else
    lib.setFileName("/System/Library/Frameworks/OpenCL.framework/OpenCL");
#endif
    check(lib.load(), "OpenCL unavailable");
    H platforms[16];
    unsigned count = 0;
    run("clGetPlatformIDs", 16u, platforms, &count);
    for (unsigned i = 0; i < std::min(count, 16u); i++)
      if (!call<int>("clGetDeviceIDs", platforms[i], 4ull, 1u, &device,
                     (void *)nullptr))
        break;
    check(device, "no OpenCL GPU");
    char model[512] = {};
    run("clGetDeviceInfo", device, 0x102bu, sizeof(model), model,
        (void *)nullptr);
    name = model;
    H nil = nullptr;
    ctx = call<H>("clCreateContext", nil, 1u, &device, nil, nil, nil);
    check(ctx, "context failed");
    q = call<H>("clCreateCommandQueue", ctx, device, 0ull, nil);
    check(q, "queue failed");
    const char *src = R"CLC(
 #pragma OPENCL EXTENSION cl_khr_fp64 : enable
 __kernel void relax(__global const double *p,__global double *dst,__global const int *off,__global const int *ids,__global const double *args){
 int i=get_global_id(0);double3 x=vload3(i,p),d=x-vload3(0,args);
 double w=fmax(0.0,1.0-dot(d,d)/args[3]);double3 avg=(double3)(0);
 for(int j=off[i];j<off[i+1];j++)avg+=vload3(ids[j],p);
 vstore3(x+(avg/(double)(off[i+1]-off[i])-x)*(w*w*args[4]),i,dst);
 })CLC";
    if (image)
      src = traceSource;
    if (gas)
      src = gasSource;
    if (liquid)
      src = R"CL(
#pragma OPENCL EXTENSION cl_khr_fp64 : enable
#pragma OPENCL FP_CONTRACT OFF
__kernel void pressure(__global const int*offset,__global const int*ids,
 __global const double*grad,__global const double*rho,
 __global double*lambda,__global double*result,int phase){
 int i=get_global_id(0);
 double3 sum=(double3)(0.0);
 double den=0;
 for(int j=offset[i];j<offset[i+1];j++){
   double3 g=vload3(j,grad);
   if(!phase){sum+=g;den+=dot(g,g);}
   else sum+=g*(lambda[i]+lambda[ids[j]])*.55;
 }
 if(!phase)lambda[i]=-fmax(0.,rho[i]-1.)/(den+dot(sum,sum)+.005);
 else vstore3(sum,i,result);
})CL";
    prog = call<H>("clCreateProgramWithSource", ctx, 1u, &src, nil, nil);
    check(prog, "program failed");
    int err = call<int>("clBuildProgram", prog, 1u, &device, nil, nil, nil);
    if (err) {
      size_t n = 0;
      call<int>("clGetProgramBuildInfo", prog, device, 0x1183u, size_t(0), nil,
                &n);
      QByteArray log(std::min(n, size_t(32768)), 0);
      call<int>("clGetProgramBuildInfo", prog, device, 0x1183u,
                size_t(log.size()), log.data(), nil);
      check(false, "OpenCL program failed " + QString::fromUtf8(log));
    }
    kernel = call<H>("clCreateKernel", prog,
                     liquid  ? "pressure"
                     : gas   ? "gasStep"
                     : image ? "rayImage"
                             : "relax",
                     nil);
    check(kernel, "kernel failed");
  }
  void release(const char *fn, H h) {
    if (h)
      call<int>(fn, h);
  }
  ~Compute() {
    release("clReleaseKernel", kernel);
    release("clReleaseProgram", prog);
    release("clReleaseCommandQueue", q);
    release("clReleaseContext", ctx);
  }
  void execute(QVector<D> &p, QVector<int> &off, QVector<int> &ids,
               double *args, int iterations) {
    init();
    static_assert(sizeof(D) == 3 * sizeof(double));
    size_t n = p.size(), bytes = n * sizeof(D);
    H nil = nullptr;
    H mem[5] = {};
    auto cleanup = qScopeGuard([&] {
      for (auto m : mem)
        release("clReleaseMemObject", m);
    });
    auto buf = [&](size_t len, void *data) {
      H m = call<H>("clCreateBuffer", ctx, data ? 33ull : 1ull, len, data, nil);
      check(m, "GPU buffer allocation failed");
      return m;
    };
    mem[0] = buf(bytes, p.data());
    mem[1] = buf(bytes, nil);
    mem[2] = buf(off.size() * sizeof(int), off.data());
    mem[3] = buf(ids.size() * sizeof(int), ids.data());
    mem[4] = buf(5 * sizeof(double), args);
    for (int k = 0; k < iterations; k++) {
      for (unsigned i = 0; i < 5; i++)
        run("clSetKernelArg", kernel, i, sizeof(H), &mem[i]);
      run("clEnqueueNDRangeKernel", q, kernel, 1u, nil, &n, nil, 0u, nil, nil);
      std::swap(mem[0], mem[1]);
    }
    run("clEnqueueReadBuffer", q, mem[0], 1u, size_t(0), bytes, p.data(), 0u,
        nil, nil);
  }
};
} // namespace
J smoothCompute(Surface &s, J a) {
  double u = units(a);
  D center = xyz(a["center"]) * u;
  double r = required(a, "radius", 1e-10) * u,
         strength = required(a, "strength", 0, 1);
  int it = int(real(a["iterations"], 1, 1, 256));
  auto nb = s.neighbors();
  QVector<int> off{0}, ids;
  for (auto &row : nb) {
    check(!row.empty(), "isolated vertex");
    for (auto i : row)
      ids.append(int(i));
    off.append(ids.size());
  }
  double args[] = {center.x, center.y, center.z, r * r, strength};
  auto orig = s;
  QString backend = a["backend"].toString("auto");
  check(QStringList{"auto", "gpu", "cpu"}.contains(backend), "invalid backend");
  bool gpu = false;
  J report;
  QElapsedTimer clock;
  clock.start();
  if (backend != "cpu") {
    try {
      static Compute device;
      device.execute(s.p, off, ids, args, it);
      gpu = true;
      report["device"] = device.name;
    } catch (std::runtime_error &e) {
      if (backend == "gpu")
        throw;
      report["fallback"] = e.what();
      s = orig;
    }
  }
  report["backend"] = gpu ? "gpu" : "cpu";
  report["iterations"] = it;
  bool verify = a["verify"].toBool() || a.contains("tolerance");
  if (!gpu || verify) {
    auto p = orig.p;
    for (int k = 0; k < it; k++) {
      auto before = p;
      for (int i = 0; i < p.size(); i++) {
        D d = before[i] - center, avg{};
        double w = std::max(0., 1 - la::dot(d, d) / (r * r));
        if (!w)
          continue;
        for (int j = off[i]; j < off[i + 1]; j++)
          avg += before[ids[j]];
        p[i] += (avg / double(nb[i].size()) - before[i]) * (w * w * strength);
      }
    }
    if (gpu) {
      double error = 0;
      for (int i = 0; i < p.size(); i++)
        error = std::max(error, la::length(p[i] - s.p[i]) / u);
      report["cpu_max_error"] = error;
      check(error <= real(a["tolerance"], 1e-8, 0), "GPU verification failed");
    } else
      s.p = p;
  }
  report["elapsed_ms"] = clock.nsecsElapsed() / 1e6;
  for (int i = 0; i < s.t.size() / 3; i++)
    check(la::dot(s.normal(i), orig.normal(i)) > 0, "smoothing reversed face");
  return report;
}
namespace ray {
QString pressure(const QVector<int> &offset, const QVector<int> &ids,
                 const QVector<D> &grad, const QVector<double> &rho,
                 QVector<D> &out) {
  static Compute c;
  c.init(false, false, true);
  size_t n = rho.size();
  H m[6]{}, nil = nullptr;
  auto cleanup = qScopeGuard([&] {
    for (auto b : m)
      c.release("clReleaseMemObject", b);
  });
  auto buf = [&](size_t bytes, const void *p) {
    auto obj =
        c.call<H>("clCreateBuffer", c.ctx, p ? 36ull : 1ull, bytes, p, nil);
    check(obj, "pressure buffer allocation failed");
    return obj;
  };
  m[0] = buf(offset.size() * 4, offset.data());
  m[1] = buf(ids.size() * 4, ids.data());
  m[2] = buf(grad.size() * sizeof(D), grad.data());
  m[3] = buf(n * 8, rho.data());
  m[4] = buf(n * 8, nullptr);
  m[5] = buf(n * sizeof(D), nullptr);
  for (unsigned k = 0; k < 6; k++)
    c.run("clSetKernelArg", c.kernel, k, sizeof(H), &m[k]);
  for (int pass = 0; pass < 2; pass++) {
    c.run("clSetKernelArg", c.kernel, 6u, sizeof(pass), &pass);
    c.run("clEnqueueNDRangeKernel", c.q, c.kernel, 1u, nil, &n, nil, 0u, nil,
          nil);
  }
  c.run("clEnqueueReadBuffer", c.q, m[5], 1u, size_t(0), n * sizeof(D),
        out.data(), 0u, nil, nil);
  return c.name;
}
QString gasAdvance(QVector<float> &state, float *a, int steps) {
  static Compute c;
  c.init(false, true);
  H mem[3]{}, nil = nullptr;
  auto cleanup = qScopeGuard([&] {
    for (auto m : mem)
      c.release("clReleaseMemObject", m);
  });
  size_t n = state.size() / 4, bytes = n * 16;
  mem[0] = c.call<H>("clCreateBuffer", c.ctx, 33ull, bytes, state.data(), nil);
  mem[1] = c.call<H>("clCreateBuffer", c.ctx, 36ull, size_t(23 * 4), a, nil);
  mem[2] = c.call<H>("clCreateBuffer", c.ctx, 1ull, bytes, nil, nil);
  check(mem[0] && mem[1] && mem[2], "GPU gas allocation failed");
  for (int k = 0; k < steps; k++) {
    for (unsigned j = 0; j < 3; j++)
      c.run("clSetKernelArg", c.kernel, j, sizeof(H), &mem[j]);
    c.run("clEnqueueNDRangeKernel", c.q, c.kernel, 1u, nil, &n, nil, 0u, nil,
          nil);
    std::swap(mem[0], mem[2]);
  }
  c.run("clEnqueueReadBuffer", c.q, mem[0], 1u, size_t(0), bytes, state.data(),
        0u, nil, nil);
  return c.name;
}
static Compute &gpu() {
  static Compute c;
  c.init(true);
  return c;
}
J device() {
  auto &c = gpu();
  quint64 bytes = 0;
  unsigned units = 0;
  c.run("clGetDeviceInfo", c.device, 0x101fu, sizeof(bytes), &bytes,
        (void *)nullptr);
  c.run("clGetDeviceInfo", c.device, 0x1002u, sizeof(units), &units,
        (void *)nullptr);
  return {{"device", c.name},
          {"backend", "OpenCL"},
          {"memory_bytes", double(bytes)},
          {"compute_units", int(units)},
          {"precision", "float32"}};
}
void execute(const Buffer &nodes, const Buffer &tri, const Buffer &cam,
             const QVector<unsigned> &atlas, unsigned *output, size_t total,
             int samples) {
  auto &c = gpu();
  H nil = nullptr;
  H mem[5]{};
  auto cleanup = qScopeGuard([&] {
    for (auto m : mem)
      c.release("clReleaseMemObject", m);
  });
  auto buffer = [&](size_t n, const void *p) {
    H obj = c.call<H>("clCreateBuffer", c.ctx, p ? 36ull : 2ull, n, p, nil);
    check(obj, "OpenCL allocation failed");
    return obj;
  };
  mem[0] = buffer(nodes.size() * sizeof(F4), nodes.data());
  mem[1] = buffer(tri.size() * sizeof(F4), tri.data());
  mem[2] = buffer(cam.size() * sizeof(F4), cam.data());
  mem[3] = buffer(atlas.size() * sizeof(unsigned), atlas.data());
  mem[4] = buffer(total * sizeof(unsigned), nullptr);
  for (unsigned j = 0; j < 5; j++)
    c.run("clSetKernelArg", c.kernel, j, sizeof(H), &mem[j]);
  size_t local = 64;
  size_t block = std::max(32, 4096 / samples) * local;
  for (size_t start = 0; start < total; start += block) {
    size_t n = ((std::min(block, total - start) + local - 1) / local) * local;
    c.run("clEnqueueNDRangeKernel", c.q, c.kernel, 1u, &start, &n, &local, 0u,
          nil, nil);
  }
  c.run("clEnqueueReadBuffer", c.q, mem[4], 1u, size_t(0),
        total * sizeof(unsigned), output, 0u, nil, nil);
}
} // namespace ray
