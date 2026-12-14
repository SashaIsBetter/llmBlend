// Dimensionless density, excess heat, fuel, and vertical speed in m/s.
#ifdef GPU_BUILD
#pragma OPENCL FP_CONTRACT OFF
#define DATA __global const
#else
#define DATA const
#endif
inline void gasCell(DATA float *src,DATA float *a,int idx,
#ifdef GPU_BUILD
__global
#endif
float *out){
 int nx=(int)a[0],ny=(int)a[1],nz=(int)a[2];
 int x=idx%nx,y=(idx/nx)%ny,z=idx/(nx*ny);
 float h=a[3],dt=a[4],d=dt/h;
 float rx=(x+.5f)*h-a[5],ry=(y+.5f)*h-a[6],rz=(z+.5f)*h-a[7];
 float phase=a[22]*6.f;
 float eddy=sin(14.f*rz-phase+sin(11.f*rx))*cos(7.f*ry+phase*.8f);
 float inject=fmax(0.f,1.f-(rx*rx+ry*ry+rz*rz)/(a[8]*a[8]))*dt*a[19]*(1.f+.75f*eddy*fmin(a[21],1.f));
 float u=x-d*(a[9]-a[20]*ry+a[21]*eddy);
 float v=y-d*(a[10]+a[20]*rx+a[21]*sin(12.f*rx+9.f*rz-phase));
 float w=z-d*(a[11]+src[4*idx+3]+a[21]*.5f*cos(12.f*ry+phase));
 int i=(int)floor(u),j=(int)floor(v),k=(int)floor(w);
 float b[4]={0,0,0,0};
 for(int iz=0;iz<2;iz++)for(int iy=0;iy<2;iy++)for(int ix=0;ix<2;ix++){
  int X=i+ix,Y=j+iy,Z=k+iz;
  if(X<0||X>=nx||Y<0||Y>=ny||Z<0||Z>=nz)continue;
  float weight=(ix?u-i:1-(u-i))*(iy?v-j:1-(v-j))*(iz?w-k:1-(w-k));
  for(int c=0;c<4;c++)b[c]+=weight*src[4*(X+nx*(Y+ny*Z))+c];
 }
 float fuel=b[2]+a[12]*inject;
 float burnt=fmin(fuel,dt*a[13]*fuel);
 float heat=(b[1]+inject*a[14]+burnt*3.f)/(1+dt*a[15]);
 out[4*idx]=(b[0]+inject*a[16]+burnt*.7f)/(1+dt*a[17]);
 out[4*idx+1]=heat;
 out[4*idx+2]=fuel-burnt;
 out[4*idx+3]=(b[3]+dt*a[18]*heat)/(1+dt*1.5f);
}
#ifdef GPU_BUILD
__kernel void gasStep(DATA float*src, DATA float*a,__global float*dst){
 gasCell(src,a,get_global_id(0),dst);
}
#endif
#undef DATA
