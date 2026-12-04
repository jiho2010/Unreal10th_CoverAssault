#pragma once

class AMainGameMode;

#if !UE_BUILD_SHIPPING
namespace FoundationSmoke
{
    void StartIfRequested(AMainGameMode* Mode);
}
#endif
