#import <AVFoundation/AVFoundation.h>
#include "scene.h"

namespace {
void verifyVideo(bool ok,NSError *error,QString action){
  if(!ok)check(false,action+" "+QString::fromNSString(error.localizedDescription ?: @""));
}
}
int encodeAppleMovie(const QString& path,int width,int height,int fps,int rate,int count,
                     const std::function<QImage(int)>& frame){
 @autoreleasepool {
   NSURL *url=[NSURL fileURLWithPath:path.toNSString()];
   NSError *err=nil;
   AVAssetWriter *writer=[[AVAssetWriter alloc] initWithURL:url fileType:AVFileTypeMPEG4 error:&err];
   verifyVideo(writer!=nil,err,"Create H.264 file");
   NSDictionary *settings=@{AVVideoCodecKey:AVVideoCodecTypeH264, AVVideoWidthKey:@(width),
     AVVideoHeightKey:@(height),AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@(rate)}};
   AVAssetWriterInput *input=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
   NSDictionary *attrs=@{(__bridge NSString*)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
     (__bridge NSString*)kCVPixelBufferWidthKey:@(width),(__bridge NSString*)kCVPixelBufferHeightKey:@(height)};
   AVAssetWriterInputPixelBufferAdaptor *adaptor=[AVAssetWriterInputPixelBufferAdaptor
       assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input sourcePixelBufferAttributes:attrs];
   check([writer canAddInput:input],"Invalid H.264 settings");
   [writer addInput:input];
   BOOL started=[writer startWriting];
   verifyVideo(started,writer.error,"Start H.264 encoder");
   auto cancel=qScopeGuard([&]{[writer cancelWriting];});
   [writer startSessionAtSourceTime:kCMTimeZero];
   for(int i=0;i<count;i++) @autoreleasepool {
     auto image=frame(i);
     QElapsedTimer timer;timer.start();
     while(!input.readyForMoreMediaData){
       verifyVideo(writer.status==AVAssetWriterStatusWriting && timer.elapsed()<60000,writer.error,"Encoder stalled");
       QThread::msleep(2);
     }
     CVPixelBufferRef pixel=nullptr;
     check(adaptor.pixelBufferPool && CVPixelBufferPoolCreatePixelBuffer(nullptr,adaptor.pixelBufferPool,&pixel)==kCVReturnSuccess,"Pixel buffer allocation");
     auto release=qScopeGuard([&]{CVPixelBufferRelease(pixel);});
     check(CVPixelBufferLockBaseAddress(pixel,0)==kCVReturnSuccess,"Pixel buffer lock");
     auto base=static_cast<unsigned char*>(CVPixelBufferGetBaseAddress(pixel));
     for(int y=0;y<height;y++)memcpy(base+y*CVPixelBufferGetBytesPerRow(pixel),image.constScanLine(y),width*4);
     CVPixelBufferUnlockBaseAddress(pixel,0);
     BOOL appended=[adaptor appendPixelBuffer:pixel withPresentationTime:CMTimeMake(i,fps)];
     verifyVideo(appended,writer.error,"Append video frame");
   }
   [input markAsFinished];
   [writer endSessionAtSourceTime:CMTimeMake(count,fps)];
   auto done=dispatch_semaphore_create(0);
   [writer finishWritingWithCompletionHandler:^{dispatch_semaphore_signal(done);}];
   check(dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,120LL*NSEC_PER_SEC))==0,"Video finalize timeout");
   verifyVideo(writer.status==AVAssetWriterStatusCompleted,writer.error,"Finalize H.264");
   cancel.dismiss();
   AVURLAsset *asset=[AVURLAsset URLAssetWithURL:url options:nil];
   AVAssetTrack *track=[asset tracksWithMediaType:AVMediaTypeVideo].firstObject;
   check(track!=nil,"No saved video track");
   AVAssetReader *reader=[[AVAssetReader alloc]initWithAsset:asset error:&err];
   verifyVideo(reader!=nil,err,"Read video");
   AVAssetReaderTrackOutput *output=[AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:@{(__bridge NSString*)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)}];
   check([reader canAddOutput:output],"No H.264 decoder");
   [reader addOutput:output];
   BOOL reading=[reader startReading];
   verifyVideo(reading,reader.error,"Start H.264 decode");
   int decoded=0;
   while(CMSampleBufferRef sample=[output copyNextSampleBuffer]){CFRelease(sample);decoded++;}
   verifyVideo(reader.status==AVAssetReaderStatusCompleted,reader.error,"Decode H.264");
   return decoded;
 }
}
