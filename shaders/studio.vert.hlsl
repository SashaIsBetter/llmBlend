struct Constants {
 column_major float4x4 viewProjection;
 float4 rows[3];
 float4 sun;
};
[[vk::push_constant]] ConstantBuffer<Constants> frame;
struct Output {
 float4 clip : SV_Position;
 [[vk::location(0)]] float3 p : TEXCOORD0;
 [[vk::location(1)]] float3 color : TEXCOORD1;
 [[vk::location(2)]] float4 mat : TEXCOORD2;
 [[vk::location(3)]] float3 edge : TEXCOORD3;
};
Output main(float3 vertex : POSITION, float3 base : COLOR, float4 properties : TEXCOORD0, uint index : SV_VertexID) {
 Output o;
 float4 v=float4(vertex,1);
 o.p=float3(dot(frame.rows[0],v),dot(frame.rows[1],v),dot(frame.rows[2],v));
 o.clip=mul(frame.viewProjection,float4(o.p,1));
 o.color=base; o.mat=properties; o.edge=0; o.edge[index%3]=1;
 return o;
}
