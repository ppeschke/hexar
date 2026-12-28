#version 330 core

out vec4 FragColor;
in vec3 Position;
in vec3 Normal;

uniform vec4 diffuse;
uniform vec4 emissive;
uniform float usual;	// how much of the usual light there is
uniform vec4 flares[4];	// where each is, and how strongly it burns (0 for none)
uniform bool even;	// lit the same wherever it is on the board, and never so brightly that its shape is lost

// The two lights the Direct3D version had.
const vec3 sunDirection = vec3(0.5, -1.0, -1.0);
const float sunBrightness = 0.7;
const vec3 lampPosition = vec3(0.0, 7.0, 5.0);
const float lampFalloff = 0.125;	// brightness is 1 / (falloff * distance)

// Warm light on whatever is near a flare. Part of it is the flare's own color, so it shows on any color of tile.
vec3 FlareLight(vec3 normal)
{
	vec3 sum = vec3(0.0);
	for (int i = 0; i < 4; ++i)
	{
		vec3 toFlare = flares[i].xyz - Position;
		float away = max(length(toFlare), 0.001);
		sum += flares[i].w * max(dot(normal, toFlare / away), 0.0) / (1.0 + 0.045 * away * away) * vec3(1.0, 0.62, 0.3);
	}
	return sum * (diffuse.rgb + 0.35);
}

void main()
{
	vec3 normal = normalize(Normal);
	float light = sunBrightness * max(dot(normal, -normalize(sunDirection)), 0.0);

	if (even)
	{
		FragColor = vec4(diffuse.rgb * (0.45 + 0.55 * max(dot(normal, normalize(vec3(-0.5, 1.0, 0.6))), 0.0)) * usual + FlareLight(normal), 1.0);
		return;
	}

	vec3 toLamp = lampPosition - Position;
	float far = max(length(toLamp), 0.001);
	light += max(dot(normal, toLamp / far), 0.0) / (lampFalloff * far);

	FragColor = vec4(min(diffuse.rgb * light + emissive.rgb, 1.0) * usual + FlareLight(normal), 1.0);
}
