// Shared by the vertex and fragment stages. UV distances set the scale of the waves.
layout(push_constant) uniform WaterPushConstants
{
    vec4 baseColor;
    vec4 deepColorAbsorption;
    vec4 flowDisplacementTurbulence;
    vec4 refractionFoamTime;
    vec4 viewport;
}
water;
