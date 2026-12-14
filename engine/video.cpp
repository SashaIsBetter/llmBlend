#include "model.h"
#include <QPainter>
#ifdef _WIN32
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <windows.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
namespace {
void requireMF(HRESULT hr) {
  check(SUCCEEDED(hr),
        "Windows Media Foundation error " + QString::number(unsigned(hr), 16));
}
#else
namespace {
#endif
struct Frame {
  QString path, blend;
  double amount = 0;
};
} // namespace
J encodeVideo(J a, QString path) {
  int fps = a.contains("fps") ? integer(a["fps"], 1, 120) : 24;
  int rate = a.contains("bitrate") ? integer(a["bitrate"], 100000, 100000000)
                                   : 8000000;
  QVector<Frame> timeline;
  for (auto v : a["clips"].toArray()) {
    J item = v.toObject();
    A list = item["paths"].toArray();
    int n = list.size();
    check(n > 0, "empty job");
    auto field = [&](QString k, int d, int l, int h) {
      return item.contains(k) ? integer(item[k], l, h) : d;
    };
    int first = field("first", 0, 0, n - 1),
        last = field("last", n - 1, first, n - 1),
        repeat = field("repeat", 1, 1, 100);
    int fade = field("transition", 0, 0,
                     std::min(int(timeline.size()), last - first + 1));
    for (int r = 0; r < repeat; r++) {
      int start = timeline.size() - fade;
      for (int j = 0; j <= last - first; j++) {
        QString file =
            list.at(item["reverse"].toBool() ? last - j : first + j).toString();
        if (j < fade) {
          auto &f = timeline[start + j];
          check(f.blend.isEmpty(), "overlapping transitions");
          f.blend = file;
          f.amount = double(j + 1) / (fade + 1);
        } else
          timeline.append(Frame{file});
        check(timeline.size() <= 7200, "7200 frame limit");
      }
      fade = 0;
    }
  }
  check(!timeline.empty(), "no frames");
  QImage reference(timeline.front().path);
  int w = reference.width(), h = reference.height();
  check(w >= 64 && h >= 64 && w % 2 == 0 && h % 2 == 0 && w <= 3840 &&
            h <= 2160,
        "use even dimensions 64 to 3840x2160");
  check(qint64(w) * h * timeline.size() <= 2400000000ll, "video pixel budget");
#ifdef _WIN32
  requireMF(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
  auto com = qScopeGuard([] { CoUninitialize(); });
  requireMF(MFStartup(MF_VERSION));
  auto mf = qScopeGuard([] { MFShutdown(); });
#endif
  check(!QFile::exists(path), "video path exists");
  auto tmp = path + ".partial.mp4";
  check(!QFile::exists(tmp), "temporary path exists");
  auto cleanup = qScopeGuard([&] { QFile::remove(tmp); });
#ifdef _WIN32
  auto filename = QDir::toNativeSeparators(tmp).toStdWString();
  ComPtr<IMFSinkWriter> writer;
  requireMF(
      MFCreateSinkWriterFromURL(filename.c_str(), nullptr, nullptr, &writer));
  auto format = [&](const GUID &codec) {
    ComPtr<IMFMediaType> type;
    requireMF(MFCreateMediaType(&type));
    requireMF(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
    requireMF(type->SetGUID(MF_MT_SUBTYPE, codec));
    requireMF(
        type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    requireMF(MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, w, h));
    requireMF(MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, fps, 1));
    requireMF(MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
    return type;
  };
  auto out = format(MFVideoFormat_H264);
  requireMF(out->SetUINT32(MF_MT_AVG_BITRATE, rate));
  DWORD stream;
  requireMF(writer->AddStream(out.Get(), &stream));
  auto in = format(MFVideoFormat_RGB32);
  requireMF(in->SetUINT32(MF_MT_DEFAULT_STRIDE, UINT32(-4 * w)));
  requireMF(writer->SetInputMediaType(stream, in.Get(), nullptr));
  requireMF(writer->BeginWriting());
#else
  QProcess writer;
  writer.start("ffmpeg",{"-nostdin","-loglevel","error","-f","rawvideo","-pix_fmt","bgra","-s",QString("%1x%2").arg(w).arg(h),"-r",QString::number(fps),"-i","pipe:0","-c:v","libx264","-b:v",QString::number(rate),"-pix_fmt","yuv420p","-movflags","+faststart",tmp});
  check(writer.waitForStarted(),"FFmpeg unavailable");
#endif
  for (int i = 0; i < timeline.size(); i++) {
    auto frame = timeline[i];
    QImage image(frame.path);
    check(image.size() == reference.size(), "clip size mismatch");
    if (!frame.blend.isEmpty()) {
      QImage overlay(frame.blend);
      check(overlay.size() == image.size(), "transition size mismatch");
      QPainter painter(&image);
      painter.setOpacity(frame.amount);
      painter.drawImage(0, 0, overlay);
    }
    image = image.convertToFormat(QImage::Format_RGB32);
#ifdef _WIN32
    ComPtr<IMFMediaBuffer> buffer;
    DWORD size = w * h * 4;
    requireMF(MFCreateMemoryBuffer(size, &buffer));
    BYTE *pixels = nullptr;
    requireMF(buffer->Lock(&pixels, nullptr, nullptr));
    for (int y = 0; y < h; y++)
      memcpy(pixels + 4 * w * y, image.constScanLine(h - 1 - y), 4 * w);
    requireMF(buffer->Unlock());
    requireMF(buffer->SetCurrentLength(size));
    ComPtr<IMFSample> sample;
    requireMF(MFCreateSample(&sample));
    requireMF(sample->AddBuffer(buffer.Get()));
    auto t = 10000000ll * i / fps;
    requireMF(sample->SetSampleTime(t));
    requireMF(sample->SetSampleDuration(10000000ll * (i + 1) / fps - t));
    requireMF(writer->WriteSample(stream, sample.Get()));
#else
    auto size=image.sizeInBytes();
    check(writer.write(reinterpret_cast<const char*>(image.constBits()),size)==size,"FFmpeg write failed");
    while(writer.bytesToWrite()>size)check(writer.waitForBytesWritten(60000),"encoder stalled");
#endif
  }
#ifdef _WIN32
  requireMF(writer->Finalize());
  writer.Reset();
  ComPtr<IMFSourceReader> reader;
  requireMF(MFCreateSourceReaderFromURL(filename.c_str(), nullptr, &reader));
  ComPtr<IMFMediaType> decoded;
  requireMF(MFCreateMediaType(&decoded));
  requireMF(decoded->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
  requireMF(decoded->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12));
  requireMF(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM,
                                        nullptr, decoded.Get()));
  int frames = 0;
  for (int i = 0; i < timeline.size() + 128; i++) {
    DWORD flags = 0;
    ComPtr<IMFSample> sample;
    requireMF(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0,
                                 nullptr, &flags, nullptr, &sample));
    if (sample)
      frames++;
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
      break;
  }
  reader.Reset();
#else
  writer.closeWriteChannel();
  check(writer.waitForFinished(120000)&&writer.exitCode()==0,"FFmpeg encode failed");
  QProcess probe;
  probe.start("ffprobe",{"-v","error","-select_streams","v:0","-count_frames","-show_entries","stream=nb_read_frames","-of","csv=p=0",tmp});
  check(probe.waitForFinished(120000)&&probe.exitCode()==0,"FFprobe failed");
  int frames=probe.readAllStandardOutput().trimmed().toInt();
#endif
  check(frames == timeline.size(), "decoded frame count mismatch");
  check(QFile::rename(tmp, path), "cannot finalize video");
  cleanup.dismiss();
  return {{"path", path},
          {"fps", fps},
          {"decoded_frames", frames},
          {"width", w},
          {"height", h},
          {"seconds", double(frames) / fps},
          {"bytes", QFileInfo(path).size()}};
}
