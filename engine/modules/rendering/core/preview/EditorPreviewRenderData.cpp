#include "EditorPreviewRenderData.h"

bool EditorPreviewRenderData::valid() const
{
    return enabled && viewport.valid() && colorTextureID != 0;
}
