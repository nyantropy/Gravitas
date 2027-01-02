// Keep in sync with CameraUBO.h. All world pipelines use this descriptor.
const int MAX_DIRECTIONAL_LIGHTS = 2;
const int MAX_POINT_LIGHTS = 16;
const int MAX_SPOT_LIGHTS = 16;

layout(set = 0, binding = 0) uniform CameraUBO
{
    mat4 view;
    mat4 proj;
    vec4 cameraPosition;
    vec4 lightingCountsAmbient;
    vec4 environmentParameters;
    vec4 directionalDirectionIntensity[MAX_DIRECTIONAL_LIGHTS];
    vec4 directionalColor[MAX_DIRECTIONAL_LIGHTS];
    vec4 pointPositionRange[MAX_POINT_LIGHTS];
    vec4 pointColorIntensity[MAX_POINT_LIGHTS];
    vec4 spotPositionRange[MAX_SPOT_LIGHTS];
    vec4 spotDirectionIntensity[MAX_SPOT_LIGHTS];
    vec4 spotColorInnerCone[MAX_SPOT_LIGHTS];
    vec4 spotOuterCone[MAX_SPOT_LIGHTS];
    vec4 skyColor;
    vec4 groundColor;
    vec4 fogColorDensity;
    vec4 pointFalloff[(MAX_POINT_LIGHTS + 3) / 4];
    mat4 shadowViewProjection;
    // x selects the spot, y and z select the two point-light shadow maps.
    // w is zero for a full-resolution 3x3 filter, otherwise the single-tap resolution divisor.
    ivec4 shadowIndices;
    vec4 heightClip;
}
cam;
