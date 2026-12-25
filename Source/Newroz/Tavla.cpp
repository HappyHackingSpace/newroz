#include "Tavla.h"

FTavlaBoard FTavlaBoard::Start()
{
	FTavlaBoard Board;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Board.On[Side][24] = 2;
		Board.On[Side][13] = 5;
		Board.On[Side][8] = 3;
		Board.On[Side][6] = 5;
	}
	return Board;
}

int32 FTavlaBoard::Pips(ETavlaSide Side) const
{
	int32 Sum = Waiting[int32(Side)] * Bar;
	for (int32 Point = 1; Point <= Points; ++Point)
	{
		Sum += On[int32(Side)][Point] * Point;
	}
	return Sum;
}

bool FTavlaBoard::AllHome(ETavlaSide Side) const
{
	if (Waiting[int32(Side)] > 0)
	{
		return false;
	}
	for (int32 Point = 7; Point <= Points; ++Point)
	{
		if (On[int32(Side)][Point] > 0)
		{
			return false;
		}
	}
	return true;
}

bool FTavlaBoard::CanStep(ETavlaSide Side, int32 From, int32 Die, FTavlaStep& Step) const
{
	const int32 Me = int32(Side);
	const int32 Them = int32(Other(Side));
	// A checker on the bar comes in before anything else moves
	if (From == Bar ? Waiting[Me] == 0 : (Waiting[Me] > 0 || From < 1 || From > Points || On[Me][From] == 0))
	{
		return false;
	}
	int32 To = From - Die;
	bool bHit = false;
	if (To >= 1)
	{
		const int32 Theirs = On[Them][Across(To)];
		if (Theirs >= 2)
		{
			return false;
		}
		bHit = Theirs == 1;
	}
	else
	{
		if (!AllHome(Side))
		{
			return false;
		}
		// A die larger than the point bears off only the checker furthest back
		for (int32 Above = From + 1; To < 0 && Above <= 6; ++Above)
		{
			if (On[Me][Above] > 0)
			{
				return false;
			}
		}
		To = Home;
	}
	Step = {int8(From), int8(To), int8(Die), bHit};
	return true;
}

void FTavlaBoard::Apply(ETavlaSide Side, const FTavlaStep& Step)
{
	const int32 Me = int32(Side);
	const int32 Them = int32(Other(Side));
	--(Step.From == Bar ? Waiting[Me] : On[Me][Step.From]);
	if (Step.To == Home)
	{
		++Off[Me];
		return;
	}
	if (On[Them][Across(Step.To)] == 1)
	{
		On[Them][Across(Step.To)] = 0;
		++Waiting[Them];
	}
	++On[Me][Step.To];
}

int32 FTavlaBoard::LongestSame(ETavlaSide Side, int32 Die, int32 Left, int32 NotAbove) const
{
	if (Left == 0)
	{
		return 0;
	}
	int32 Best = 0;
	// Steps of one die on different checkers can be taken in any order, so only the order from the back is searched
	for (int32 From = FMath::Min<int32>(NotAbove, Bar); From >= 1 && Best < Left; --From)
	{
		FTavlaStep Step;
		if (CanStep(Side, From, Die, Step))
		{
			FTavlaBoard Next = *this;
			Next.Apply(Side, Step);
			Best = FMath::Max(Best, 1 + Next.LongestSame(Side, Die, Left - 1, From));
		}
	}
	return Best;
}

int32 FTavlaBoard::Longest(ETavlaSide Side, const FTavlaDice& Dice) const
{
	if (Dice.IsEmpty())
	{
		return 0;
	}
	if (Dice.Num() != 2 || Dice[0] == Dice[1])
	{
		return LongestSame(Side, Dice[0], Dice.Num(), Bar);
	}
	int32 Best = 0;
	for (int32 First = 0; First < 2 && Best < 2; ++First)
	{
		for (int32 From = Bar; From >= 1 && Best < 2; --From)
		{
			FTavlaStep Step;
			if (CanStep(Side, From, Dice[First], Step))
			{
				FTavlaBoard Next = *this;
				Next.Apply(Side, Step);
				Best = FMath::Max(Best, 1 + Next.LongestSame(Side, Dice[1 - First], 1, Bar));
			}
		}
	}
	return Best;
}

void FTavlaBoard::Steps(ETavlaSide Side, const FTavlaDice& Dice, TArray<FTavlaStep>& Out) const
{
	Out.Reset();
	const int32 Most = Longest(Side, Dice);
	if (Most == 0)
	{
		return;
	}
	int32 Larger = 0;
	for (int32 Index = 0; Index < Dice.Num(); ++Index)
	{
		if (Dice.Find(Dice[Index]) != Index)
		{
			continue;
		}
		FTavlaDice Rest = Dice;
		Rest.RemoveAtSwap(Index);
		for (int32 From = Bar; From >= 1; --From)
		{
			FTavlaStep Step;
			if (CanStep(Side, From, Dice[Index], Step))
			{
				FTavlaBoard Next = *this;
				Next.Apply(Side, Step);
				if (1 + Next.Longest(Side, Rest) == Most)
				{
					Out.Add(Step);
					Larger = FMath::Max<int32>(Larger, Step.Die);
				}
			}
		}
	}
	// Either die could be played but not both: it has to be the larger one
	if (Most == 1 && Dice.Num() == 2)
	{
		Out.RemoveAll([Larger](const FTavlaStep& Step) { return Step.Die != Larger; });
	}
}

void FTavlaBoard::TurnsSame(ETavlaSide Side, int32 Die, int32 Left, int32 NotAbove, FTavlaTurn& Taken, TSet<FTavlaBoard>& Seen, TArray<FTavlaTurn>& Out) const
{
	if (Left == 0)
	{
		bool bKnown = false;
		Seen.Add(*this, &bKnown);
		if (!bKnown)
		{
			Out.Add(Taken);
		}
		return;
	}
	for (int32 From = FMath::Min<int32>(NotAbove, Bar); From >= 1; --From)
	{
		FTavlaStep Step;
		if (CanStep(Side, From, Die, Step))
		{
			FTavlaBoard Next = *this;
			Next.Apply(Side, Step);
			// Only ways that still use every die that can be used
			if (Next.LongestSame(Side, Die, Left - 1, From) == Left - 1)
			{
				Taken.Add(Step);
				Next.TurnsSame(Side, Die, Left - 1, From, Taken, Seen, Out);
				Taken.Pop();
			}
		}
	}
}

void FTavlaBoard::Turns(ETavlaSide Side, const FTavlaDice& Dice, TArray<FTavlaTurn>& Out) const
{
	Out.Reset();
	const int32 Most = Longest(Side, Dice);
	if (Most == 0)
	{
		return;
	}
	TSet<FTavlaBoard> Seen;
	FTavlaTurn Taken;
	if (Dice.Num() != 2 || Dice[0] == Dice[1])
	{
		// One die several times: from the back, as in LongestSame, which reaches every position any other order does
		TurnsSame(Side, Dice[0], Most, Bar, Taken, Seen, Out);
		return;
	}
	TArray<FTavlaStep> First;
	Steps(Side, Dice, First);
	for (const FTavlaStep& Step : First)
	{
		FTavlaBoard After = *this;
		After.Apply(Side, Step);
		Taken = {Step};
		TArray<FTavlaStep> Second;
		After.Steps(Side, {int8(Dice[0] + Dice[1] - Step.Die)}, Second);
		if (Second.IsEmpty())
		{
			bool bKnown = false;
			Seen.Add(After, &bKnown);
			if (!bKnown)
			{
				Out.Add(Taken);
			}
		}
		for (const FTavlaStep& Then : Second)
		{
			FTavlaBoard Last = After;
			Last.Apply(Side, Then);
			bool bKnown = false;
			Seen.Add(Last, &bKnown);
			if (!bKnown)
			{
				Out.Add({Step, Then});
			}
		}
	}
}

float FTavlaBoard::Worth(ETavlaSide Side) const
{
	const int32 Me = int32(Side);
	const int32 Them = int32(Other(Side));
	float Value = float(Pips(Other(Side)) - Pips(Side));
	// The furthest back of theirs, in my count: anything of mine in front of it can still be hit.
	// One of theirs on the bar has the whole board in front of it.
	int32 TheirBack = Waiting[Them] > 0 ? 0 : Points + 1;
	for (int32 Point = 1; Point <= Points && TheirBack > Points; ++Point)
	{
		if (On[Them][Across(Point)] > 0)
		{
			TheirBack = Point;
		}
	}
	int32 Held = 0;
	for (int32 Point = 1; Point <= Points; ++Point)
	{
		const int32 Mine = On[Me][Point];
		if (Mine == 1 && Point > TheirBack)
		{
			// A lone checker they have yet to pass: the nearer home it is, the more a hit costs
			Value -= 7.f + (Points + 1 - Point) * 0.45f;
		}
		else if (Mine >= 2 && Point <= 8)
		{
			Value += Point <= 6 ? 4.5f : 3.f;
			Held += Point <= 6;
		}
	}
	// Theirs on the bar are worth more the fewer points they can come in on
	Value += Waiting[Them] * (9.f + Held * 3.5f);
	Value += Off[Me] * 3.f;
	return Value;
}

FTavlaGame::FTavlaGame(int32 Seed)
	: Table(FTavlaBoard::Start())
	, Chance(Seed)
{
}

void FTavlaGame::Roll()
{
	if (Now != ETavlaPhase::Rolling)
	{
		return;
	}
	int32 First = Chance.RandRange(1, 6);
	int32 Second = Chance.RandRange(1, 6);
	if (!bOpened)
	{
		// Each throws one die and the higher begins with the two of them; equal throws are thrown again
		while (First == Second)
		{
			First = Chance.RandRange(1, 6);
			Second = Chance.RandRange(1, 6);
		}
		Mover = First > Second ? ETavlaSide::Player : ETavlaSide::Rival;
		bOpened = true;
	}
	Thrown = {int8(First), int8(Second)};
	Dice = Thrown;
	if (First == Second)
	{
		Dice.Append({int8(First), int8(First)});
	}
	++Count;
	bBlocked = false;
	Now = ETavlaPhase::Moving;
	Settle();
	bBlocked = Now == ETavlaPhase::Rolling;
}

bool FTavlaGame::Play(const FTavlaStep& Step)
{
	TArray<FTavlaStep> Allowed;
	if (Now != ETavlaPhase::Moving || (Steps(Allowed), !Allowed.Contains(Step)))
	{
		return false;
	}
	Table.Apply(Mover, Step);
	Dice.RemoveSingleSwap(Step.Die);
	Settle();
	return true;
}

void FTavlaGame::Settle()
{
	if (Table.Won(Mover))
	{
		Now = ETavlaPhase::Over;
		Dice.Reset();
		return;
	}
	if (Table.Longest(Mover, Dice) == 0)
	{
		Dice.Reset();
		Mover = Other(Mover);
		Now = ETavlaPhase::Rolling;
	}
}

FTavlaTurn FTavlaGame::Choose() const
{
	TArray<FTavlaTurn> All;
	Table.Turns(Mover, Dice, All);
	FTavlaTurn Best;
	float BestWorth = -TNumericLimits<float>::Max();
	for (const FTavlaTurn& Line : All)
	{
		FTavlaBoard After = Table;
		for (const FTavlaStep& Step : Line)
		{
			After.Apply(Mover, Step);
		}
		const float Worth = After.Won(Mover) ? TNumericLimits<float>::Max() : After.Worth(Mover);
		if (Worth > BestWorth)
		{
			BestWorth = Worth;
			Best = Line;
		}
	}
	return Best;
}

void FTavlaGame::Set(const FTavlaBoard& Position, ETavlaSide ToMove, const FTavlaDice& With)
{
	Table = Position;
	Mover = ToMove;
	Thrown = With;
	Dice = With;
	bOpened = true;
	bBlocked = false;
	Now = With.IsEmpty() ? ETavlaPhase::Rolling : ETavlaPhase::Moving;
}
