#include "EditorPreviewRenderData.h"

bool EditorPreviewRenderData::valid() const
{
    return enabled && width > 0 && height > 0 && colorTextureID != 0;
}
