#include <.base.slang>
#include <.colors.slang>

using namespace Structs;
using namespace Normals;
using namespace Utils;
using namespace Fog;

typedef Input VSInput;
typedef Output VSOutput;

BINDING_IMG(0)
Sampler2D diffuseTexture;

BINDING_CBV(0)
ConstantBuffer<mat4> uModel;

BINDING_CBV(1)
ConstantBuffer<mat4> uView;

BINDING_CBV(2)
ConstantBuffer<mat4> uProjection;

BINDING_CBV(3)
ConstantBuffer<float> depth;


[shader("vertex")]
VSOutput vertMain(VSInput input)
{
    return getPosition(uModel, uView, uProjection, input);
}

struct PSOutput
{
    vec4 color : SV_Target;
    float depth : SV_Depth;
};

[shader("fragment")]
PSOutput fragMain(VSOutput input)
{
    PSOutput output;

    vec4 texColor = diffuseTexture.Sample(input.TexCoord);

	float edgeFactor = edgeDarken(input.TexCoord, DEFAULT_EDGE_INNER, DEFAULT_EDGE_OUTER, DEFAULT_EDGE_STRENGTH);

    output.color = texColor * edgeFactor;
    output.depth = depth;

    return output;
}
