#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 Position;
out vec3 Normal;

uniform mat4 world;
uniform mat4 view;
uniform mat4 projection;

void main()
{
	vec4 at = world * vec4(aPos, 1.0);
	Position = at.xyz;
	Normal = mat3(world) * aNormal;	// fine while models are only scaled evenly
	gl_Position = projection * view * at;
}
