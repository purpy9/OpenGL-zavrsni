#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;

uniform vec3 uCameraPos;
uniform vec4 uColor;
uniform float uFadeRadius;

void main()
{
	float dist = distance(vWorldPos, uCameraPos);
	
	float fadeStart = uFadeRadius * 0.8;
	float fadeFactor = smoothstep(fadeStart, uFadeRadius, dist);
	
	float alpha = 1.0 - fadeFactor;

	FragColor = vec4(uColor.rgb, uColor.a * alpha);
}