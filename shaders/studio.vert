#version 450
layout(location=0) in vec3 point;
layout(location=1) in vec3 base;
layout(location=2) in vec4 properties;
layout(push_constant) uniform Frame { mat4 matrix; vec4 rows[3]; vec4 sun; } frame;
layout(location=0) out vec3 p;
layout(location=1) out vec3 color;
layout(location=2) out vec4 mat;
layout(location=3) out vec3 edge;
void main(){
 vec4 v=vec4(point,1);
 p=vec3(dot(frame.rows[0],v),dot(frame.rows[1],v),dot(frame.rows[2],v));
 gl_Position=frame.matrix*vec4(p,1);
 color=base; mat=properties; edge=vec3(0);edge[gl_VertexIndex%3]=1;
}
