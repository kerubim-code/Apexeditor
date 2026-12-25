#pragma once

#include <d3d11.h>

#include "imgui.h"

namespace apex::respreview {

bool Init(ID3D11Device* device);

void Release();

ImTextureID Texture();

bool Ready();

}
