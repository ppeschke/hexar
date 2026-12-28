#version 330 core

out vec4 FragColor;
in vec3 Position;
in vec3 Normal;

uniform vec4 diffuse;
uniform vec4 emissive;

// The two lights the Direct3D version had.
const vec3 sunDirection = vec3(0.5, -1.0, -1.0);
const float sunBrightness = 0.7;
const vec3 lampPosition = vec3(0.0, 7.0, 5.0);
const float lampFalloff = 0.125;	// brightness is 1 / (falloff * distance)

void main()
{
	vec3 normal = normalize(Normal);
	float light = sunBrightness * max(dot(normal, -normalize(sunDirection)), 0.0);

	vec3 toLamp = lampPosition - Position;
	float far = max(length(toLamp), 0.001);
	light += max(dot(normal, toLamp / far), 0.0) / (lampFalloff * far);

	FragColor = vec4(min(diffuse.rgb * light + emissive.rgb, 1.0), 1.0);
}
