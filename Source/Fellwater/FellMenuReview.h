#pragma once

class AFellwaterWalker;

void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall);
void ReviewFreeLocation(class UWorld& World);
#if !UE_BUILD_SHIPPING
void EndFlashCheck();
#endif
