#pragma once

class AFellwaterWalker;

void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall);
void ReviewFreeLocation(class UWorld& World);
#if !UE_BUILD_SHIPPING
void StartGraphicsAudit(AFellwaterWalker& Walker);
void StartCalibrationReview(AFellwaterWalker& Walker);
void EndFlashCheck();
void MarkLoadingReview();
void MarkSkyReview();
void MarkTurnReview();
void FinishBayMenuReview();
void FinishPictureReview();
#endif
