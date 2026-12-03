#pragma once
class AMainGameMode;
#if !UE_BUILD_SHIPPING
namespace CombatSmoke { void StartIfRequested(AMainGameMode* Mode); }
#endif
