#pragma once

#include "ZeroG/Gameplay/Data/SwordQiSettings.h"

// Per activation. Overlapping weapon and body traces share a damage window.
struct FOrdinaryHitWindow
{
	void Begin(const UObject* Source)
	{
		if (Sources.IsEmpty())
		{
			++Segment;
			Targets = MakeShared<FSwordQiHitTargets>();
		}
		Sources.Add(Source);
	}

	void End(const UObject* Source) { Sources.Remove(Source); }

	uint32 ActiveSegment() const { return Sources.IsEmpty() ? 0 : Segment; }

	bool Accepts(uint32 ReportedSegment) const
	{
		return ReportedSegment != 0 && ReportedSegment == ActiveSegment();
	}

	TSharedPtr<FSwordQiHitTargets> Targets;

private:
	TSet<TWeakObjectPtr<const UObject>> Sources;
	uint32 Segment = 0;
};
