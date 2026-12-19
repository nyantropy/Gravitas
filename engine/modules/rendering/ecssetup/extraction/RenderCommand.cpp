#include "RenderCommand.h"

bool SubmeshMaterialRuntimeBinding::valid() const
{
    return material.valid() && materialGpu.valid();
}
