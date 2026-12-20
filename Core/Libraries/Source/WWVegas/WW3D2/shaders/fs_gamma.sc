$input v_texcoord0

// GenOnline @feature bobtista 13/12/2026 Brightness pass. Maps each 8 bit channel of the frame through the 256 entry
// gamma ramp, as the hardware gamma ramp of retail does. The ramp works on display values, so with an sRGB swapchain
// the linear sample is encoded before the lookup and decoded after it.

#include <bgfx_shader.sh>

SAMPLER2D(s_tex0, 0);
SAMPLER2D(s_gammaRamp, 1);
uniform vec4 u_gammaParams;

vec3 linearToSrgb(vec3 c)
{
	vec3 lo = c * 12.92;
	vec3 hi = 1.055 * pow(c, vec3_splat(1.0 / 2.4)) - 0.055;
	return mix(lo, hi, step(vec3_splat(0.0031308), c));
}

vec3 srgbToLinear(vec3 c)
{
	vec3 lo = c / 12.92;
	vec3 hi = pow((c + 0.055) / 1.055, vec3_splat(2.4));
	return mix(lo, hi, step(vec3_splat(0.04045), c));
}

float rampLookup(float c)
{
	return texture2D(s_gammaRamp, vec2(c * (255.0 / 256.0) + (0.5 / 256.0), 0.5)).r;
}

void main()
{
	vec3 c = texture2D(s_tex0, v_texcoord0).rgb;
	if (u_gammaParams.x > 0.5)
	{
		c = linearToSrgb(clamp(c, 0.0, 1.0));
	}
	vec3 mapped = vec3(rampLookup(c.r), rampLookup(c.g), rampLookup(c.b));
	if (u_gammaParams.x > 0.5)
	{
		mapped = srgbToLinear(mapped);
	}
	gl_FragColor = vec4(mapped, 1.0);
}
