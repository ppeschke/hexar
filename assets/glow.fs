#version 330 core

out vec4 FragColor;
in vec2 UV;	// from -1 to 1 across the glow

uniform vec4 color;	// and how strong it is

void main()
{
	float edge = max(1.0 - length(UV), 0.0);
	float strength = color.a * edge * edge * (3.0 - 2.0 * edge);
	FragColor = vec4(color.rgb * strength, strength);
}
