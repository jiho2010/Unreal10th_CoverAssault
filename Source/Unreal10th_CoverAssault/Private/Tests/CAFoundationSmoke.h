#pragma once

class ACAGameMode;

#if !UE_BUILD_SHIPPING
namespace CAFoundationSmoke
{
    void StartIfRequested(ACAGameMode* Mode);
}
#endif
