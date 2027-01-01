#pragma once

#include "CoreMinimal.h"

class UCanvas;

enum class ENPCReply : uint8 { Continue, Leave, Walk, Run, Panic, Calm };

class FNPCDialogue
{
public:
	void Reset();
	void Begin(bool bScared);
	void Step(int32 Delta);
	int32 Selected() const { return Cursor; }
	FName VoiceLine() const;
	ENPCReply Choose(int32 Index);
	void Draw(UCanvas* Canvas) const;

private:
	int32 Page = 0;
	int32 NextGreeting = 0;
	int32 Cursor = 0;
};
