#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FFellAuditFlash
{
	explicit FFellAuditFlash(class UWorld& World);
	void Begin(const FString& Label);
	void Scene(class FRDGBuilder& Graph, class FSceneView& View);
	void End();

private:
	TSharedPtr<struct FFellFlashProbe> Probe;
	FDelegateHandle PresentHandle;
};
#endif
