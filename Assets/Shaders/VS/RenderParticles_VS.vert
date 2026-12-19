#version 450

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec3 inColor;

layout(location = 0) out vec3 vColor;

void main() {
	gl_Position = vec4(inPosition, 0.0, 1.0);
	gl_PointSize = 5.0;
	vColor = inColor;
}


//struct Particle
//{
//	vec2 pos;
//	vec3 color;
//};
//
//layout(set = 0, binding = 0) readonly buffer Particles { Particle data[]; } inParticles;
//
//layout(location = 0) out vec3 vColor;
//
//void main() {
//	gl_Position = vec4(inParticles.data[gl_VertexIndex].pos, 0.0, 1.0);
//	gl_PointSize = 5.0;
//	vColor = inParticles.data[gl_VertexIndex].color;
//}