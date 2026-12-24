#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/** The two who sit at a tavla board. */
enum class ETavlaSide : uint8 { Player, Rival };

inline ETavlaSide Other(ETavlaSide Side) { return Side == ETavlaSide::Player ? ETavlaSide::Rival : ETavlaSide::Player; }

/**
 * One checker moved by one die. Points are counted the mover's own way: 24 is the far end, 1 the
 * last point of the home board, and a move always goes down. From is FTavlaBoard::Bar for a checker
 * coming back in, To is FTavlaBoard::Home for one borne off.
 */
struct FTavlaStep
{
	int8 From = 0;
	int8 To = 0;
	int8 Die = 0;
	bool bHit = false;

	bool operator==(const FTavlaStep& Else) const { return From == Else.From && To == Else.To && Die == Else.Die; }
};

using FTavlaDice = TArray<int8, TInlineAllocator<4>>;
using FTavlaTurn = TArray<FTavlaStep, TInlineAllocator<4>>;

/**
 * The checkers on a tavla board and the rules for moving them: entering from the bar first, no
 * landing on a point the other side holds with two or more, hitting a lone checker, bearing off
 * only once all fifteen are home, and using as many of the dice as can be used (the larger one
 * when only one of two can). No doubling cube; that is not played at a coffeehouse table.
 */
struct NEWROZ_API FTavlaBoard
{
	static constexpr int32 Points = 24;
	static constexpr int32 Checkers = 15;
	static constexpr int8 Bar = 25;
	static constexpr int8 Home = 0;

	/** Checkers of each side on each point, in that side's own count; [0] is unused. */
	int8 On[2][Points + 1] = {};
	int8 Waiting[2] = {};
	int8 Off[2] = {};

	static FTavlaBoard Start();
	/** The same point in the other side's count. */
	static int32 Across(int32 Point) { return Points + 1 - Point; }

	int32 At(ETavlaSide Side, int32 Point) const { return On[int32(Side)][Point]; }
	/** Pips left to bear everything off; a checker on the bar counts 25. */
	int32 Pips(ETavlaSide Side) const;
	bool AllHome(ETavlaSide Side) const;
	bool Won(ETavlaSide Side) const { return Off[int32(Side)] == Checkers; }
	/** A win before the loser has borne off a single checker counts double. */
	bool Mars(ETavlaSide Winner) const { return Won(Winner) && Off[int32(Other(Winner))] == 0; }

	/** Whether Side may move a checker from From by Die, looking at this one step only. */
	bool CanStep(ETavlaSide Side, int32 From, int32 Die, FTavlaStep& Step) const;
	void Apply(ETavlaSide Side, const FTavlaStep& Step);
	/** The most dice Side can use from here. */
	int32 Longest(ETavlaSide Side, const FTavlaDice& Dice) const;
	/** Every step Side may take now so that the turn still uses as many dice as can be used. */
	void Steps(ETavlaSide Side, const FTavlaDice& Dice, TArray<FTavlaStep>& Out) const;
	/** Every different position Side can end the turn in, with one way of getting there. */
	void Turns(ETavlaSide Side, const FTavlaDice& Dice, TArray<FTavlaTurn>& Out) const;
	/** How good the position is for Side once it has moved; higher is better. */
	float Worth(ETavlaSide Side) const;

	bool operator==(const FTavlaBoard& Else) const { return FMemory::Memcmp(this, &Else, sizeof(FTavlaBoard)) == 0; }

private:
	int32 LongestSame(ETavlaSide Side, int32 Die, int32 Left, int32 NotAbove) const;
	void TurnsSame(ETavlaSide Side, int32 Die, int32 Left, int32 NotAbove, FTavlaTurn& Taken, TSet<FTavlaBoard>& Seen, TArray<FTavlaTurn>& Out) const;
};

inline uint32 GetTypeHash(const FTavlaBoard& Board) { return FCrc::MemCrc32(&Board, sizeof(FTavlaBoard)); }

/** Where a game stands. */
enum class ETavlaPhase : uint8 { Rolling, Moving, Over };

/**
 * One game of tavla from the opening roll to the last checker borne off: whose turn it is, the
 * dice still to be used, and the rival's choice of move.
 */
class NEWROZ_API FTavlaGame
{
public:
	explicit FTavlaGame(int32 Seed);

	const FTavlaBoard& Board() const { return Table; }
	ETavlaPhase Phase() const { return Now; }
	ETavlaSide Turn() const { return Mover; }
	/** The dice as they fell this turn, and those not yet used. */
	const FTavlaDice& Rolled() const { return Thrown; }
	const FTavlaDice& Left() const { return Dice; }
	/** The side that could not move a single checker with the last roll, until the next roll. */
	bool Blocked() const { return bBlocked; }
	int32 Turns() const { return Count; }

	/** Throws the dice for whoever's turn it is; the turn passes on at once if nothing can be moved. */
	void Roll();
	/** The steps the mover may take now. */
	void Steps(TArray<FTavlaStep>& Out) const { Table.Steps(Mover, Dice, Out); }
	/** Takes one of Steps(); false if it is not one of them. */
	bool Play(const FTavlaStep& Step);
	/** The whole turn the rival would play with the dice left, best first step first. */
	FTavlaTurn Choose() const;

	/** For tests: puts the game into a given position with given dice. */
	void Set(const FTavlaBoard& Position, ETavlaSide ToMove, const FTavlaDice& With);

private:
	FTavlaBoard Table;
	FRandomStream Chance;
	FTavlaDice Thrown;
	FTavlaDice Dice;
	ETavlaSide Mover = ETavlaSide::Player;
	ETavlaPhase Now = ETavlaPhase::Rolling;
	int32 Count = 0;
	bool bBlocked = false;
	bool bOpened = false;

	void Settle();
};
