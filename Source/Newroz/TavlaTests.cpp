#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tavla.h"
#include "TavlaTable.h"

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace TavlaTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr ETavlaSide Me = ETavlaSide::Player;
	constexpr ETavlaSide Them = ETavlaSide::Rival;

	/** An empty board with the given checkers; the rest of each side's fifteen count as borne off. */
	FTavlaBoard Board(std::initializer_list<TPair<int32, int32>> Mine, std::initializer_list<TPair<int32, int32>> Theirs, int32 MyBar = 0, int32 TheirBar = 0)
	{
		FTavlaBoard Made;
		int32 Placed[2] = {MyBar, TheirBar};
		Made.Waiting[0] = int8(MyBar);
		Made.Waiting[1] = int8(TheirBar);
		for (const TPair<int32, int32>& One : Mine)
		{
			Made.On[0][One.Key] = int8(One.Value);
			Placed[0] += One.Value;
		}
		for (const TPair<int32, int32>& One : Theirs)
		{
			Made.On[1][One.Key] = int8(One.Value);
			Placed[1] += One.Value;
		}
		Made.Off[0] = int8(FTavlaBoard::Checkers - Placed[0]);
		Made.Off[1] = int8(FTavlaBoard::Checkers - Placed[1]);
		return Made;
	}

	/** The most dice that can be used, found the slow way: every order of the dice and every checker. */
	int32 SlowLongest(const FTavlaBoard& Board, ETavlaSide Side, const FTavlaDice& Dice)
	{
		int32 Best = 0;
		for (int32 Index = 0; Index < Dice.Num(); ++Index)
		{
			FTavlaDice Rest = Dice;
			Rest.RemoveAt(Index);
			for (int32 From = FTavlaBoard::Bar; From >= 1; --From)
			{
				FTavlaStep Step;
				if (Board.CanStep(Side, From, Dice[Index], Step))
				{
					FTavlaBoard Next = Board;
					Next.Apply(Side, Step);
					Best = FMath::Max(Best, 1 + SlowLongest(Next, Side, Rest));
				}
			}
		}
		return Best;
	}

	/** What must hold on any board that play can reach; empty if it does. */
	FString Broken(const FTavlaBoard& Board)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			int32 Count = Board.Waiting[Side] + Board.Off[Side];
			for (int32 Point = 1; Point <= FTavlaBoard::Points; ++Point)
			{
				Count += Board.On[Side][Point];
				if (Board.On[Side][Point] < 0)
				{
					return FString::Printf(TEXT("side %d has %d checkers on %d"), Side, Board.On[Side][Point], Point);
				}
			}
			if (Count != FTavlaBoard::Checkers)
			{
				return FString::Printf(TEXT("side %d has %d checkers in all"), Side, Count);
			}
		}
		for (int32 Point = 1; Point <= FTavlaBoard::Points; ++Point)
		{
			if (Board.On[0][Point] > 0 && Board.On[1][FTavlaBoard::Across(Point)] > 0)
			{
				return FString::Printf(TEXT("both sides stand on point %d"), Point);
			}
		}
		return FString();
	}

	/** Every position a turn can end in, found the slow way: any order, any checker, as long as the most dice are used. */
	void SlowEnds(const FTavlaBoard& Board, ETavlaSide Side, const FTavlaDice& Dice, TSet<FTavlaBoard>& Ends)
	{
		TArray<FTavlaStep> Next;
		Board.Steps(Side, Dice, Next);
		if (Next.IsEmpty())
		{
			Ends.Add(Board);
		}
		for (const FTavlaStep& Step : Next)
		{
			FTavlaBoard After = Board;
			After.Apply(Side, Step);
			FTavlaDice Rest = Dice;
			Rest.RemoveSingle(Step.Die);
			SlowEnds(After, Side, Rest, Ends);
		}
	}

	bool Has(const TArray<FTavlaStep>& Steps, int32 From, int32 To)
	{
		return Steps.ContainsByPredicate([From, To](const FTavlaStep& Step) { return Step.From == From && Step.To == To; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaStartTest, "Newroz.Tavla.Start", TavlaTest::Flags)
bool FTavlaStartTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	const FTavlaBoard Board = FTavlaBoard::Start();
	TestEqual(TEXT("nothing wrong with the opening position"), Broken(Board), FString());
	TestEqual(TEXT("pips at the start"), Board.Pips(Me), 167);
	TestEqual(TEXT("pips at the start, other side"), Board.Pips(Them), 167);
	TestFalse(TEXT("nobody starts with everything home"), Board.AllHome(Me));

	// 6-5 from the start: a back checker can run, 24 to 18 and on to 13
	TArray<FTavlaStep> Steps;
	Board.Steps(Me, {6, 5}, Steps);
	TestTrue(TEXT("24 to 18 with the 6"), Has(Steps, 24, 18));
	TestFalse(TEXT("24 to 19 with the 5 lands on their five checkers"), Has(Steps, 24, 19));
	TestFalse(TEXT("nothing bears off at the start"), Has(Steps, 6, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaBarTest, "Newroz.Tavla.Bar", TavlaTest::Flags)
bool FTavlaBarTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	// One of mine on the bar; they hold their 4 and 6 points, which are my 21 and 19
	FTavlaBoard Board = TavlaTest::Board({{13, 5}, {6, 5}}, {{4, 2}, {6, 2}, {13, 3}}, 1);
	TArray<FTavlaStep> Steps;
	Board.Steps(Me, {4, 3}, Steps);
	TestTrue(TEXT("comes in on the 3"), Has(Steps, FTavlaBoard::Bar, 22));
	TestFalse(TEXT("the 4 is held against it"), Has(Steps, FTavlaBoard::Bar, 21));
	TestFalse(TEXT("nothing else moves while one waits on the bar"), Has(Steps, 13, 10) || Has(Steps, 13, 9) || Has(Steps, 6, 3) || Has(Steps, 6, 2));

	// All six entry points held: the roll is lost
	FTavlaBoard Shut = TavlaTest::Board({{13, 5}}, {{1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2}, {6, 2}}, 1);
	TestEqual(TEXT("no die can be used against a closed board"), Shut.Longest(Me, {6, 5}), 0);
	FTavlaGame Game(1);
	Game.Set(Shut, Me, {});
	Game.Roll();
	TestTrue(TEXT("the turn passes at once"), Game.Blocked() && Game.Turn() == Them && Game.Phase() == ETavlaPhase::Rolling);

	// A hit: their lone checker on my 20 goes to their bar
	FTavlaBoard Blot = TavlaTest::Board({{24, 2}}, {{5, 1}, {13, 2}});
	FTavlaStep Step;
	TestTrue(TEXT("24 to 20 is allowed onto a lone checker"), Blot.CanStep(Me, 24, 4, Step) && Step.bHit);
	Blot.Apply(Me, Step);
	TestEqual(TEXT("the hit checker waits on the bar"), int32(Blot.Waiting[1]), 1);
	TestEqual(TEXT("and is off the point"), int32(Blot.On[1][5]), 0);
	TestEqual(TEXT("still fifteen each"), Broken(Blot), FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaBearOffTest, "Newroz.Tavla.BearOff", TavlaTest::Flags)
bool FTavlaBearOffTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	TArray<FTavlaStep> Steps;

	// One checker still outside: nothing comes off
	TavlaTest::Board({{7, 1}, {6, 2}, {3, 2}}, {{12, 2}}).Steps(Me, {6, 3}, Steps);
	TestFalse(TEXT("no bearing off with a checker on the 7"), Has(Steps, 6, 0) || Has(Steps, 3, 0));

	// All home: the exact die bears off, and so does a larger die from the furthest point back only
	const FTavlaBoard Home = TavlaTest::Board({{5, 2}, {3, 2}, {1, 1}}, {{12, 2}});
	Home.Steps(Me, {5, 3}, Steps);
	TestTrue(TEXT("5 off with the 5, 3 off with the 3"), Has(Steps, 5, 0) && Has(Steps, 3, 0));
	Home.Steps(Me, {6, 4}, Steps);
	TestTrue(TEXT("a 6 takes off the checker on the 5, the furthest back"), Has(Steps, 5, 0));
	TestFalse(TEXT("a 4 does not take off the 3 while checkers stand on the 5"), Has(Steps, 3, 0));
	TestTrue(TEXT("the 4 moves 5 to 1 instead"), Has(Steps, 5, 1));

	// Mars: the loser has taken nothing off
	FTavlaBoard Last = TavlaTest::Board({{1, 1}}, {{6, 5}, {5, 5}, {4, 5}});
	FTavlaGame Game(1);
	Game.Set(Last, Me, {2, 1});
	TestTrue(TEXT("the last checker comes off"), Game.Play({1, 0, 2}) || Game.Play({1, 0, 1}));
	TestTrue(TEXT("the game is over"), Game.Phase() == ETavlaPhase::Over && Game.Board().Won(Me));
	TestTrue(TEXT("and it is a mars"), Game.Board().Mars(Me));
	FTavlaBoard Plain = Last;
	Plain.On[1][6] = 4;
	Plain.Off[1] = 1;
	Plain.Apply(Me, {1, 0, 1});
	TestTrue(TEXT("one checker off saves the loser from a mars"), Plain.Won(Me) && !Plain.Mars(Me));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaBothDiceTest, "Newroz.Tavla.BothDice", TavlaTest::Flags)
bool FTavlaBothDiceTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	TArray<FTavlaStep> Steps;

	// Either die can be played but not both: it has to be the 6.
	// Mine on 13 and 8. They hold my 2 (so 8 cannot take the 6), my 4 (13-6-3 and 13-3-6) and my 5 (8-3).
	const FTavlaBoard Larger = TavlaTest::Board({{13, 1}, {8, 1}}, {{FTavlaBoard::Across(2), 2}, {FTavlaBoard::Across(4), 2}, {FTavlaBoard::Across(5), 2}});
	TestEqual(TEXT("only one die can be used"), Larger.Longest(Me, {6, 3}), 1);
	Larger.Steps(Me, {6, 3}, Steps);
	TestTrue(TEXT("the 6 from the 13 is the only move"), Steps.Num() == 1 && Has(Steps, 13, 7));

	// Both dice can be used only one way round. Mine on 10 and 4; they hold my 6 (so 10 cannot take the 4)
	// and my 3 (so 4 cannot take the 1). 10 to 9 with the 1 and then 9 to 5 with the 4 uses both.
	const FTavlaBoard Order = TavlaTest::Board({{10, 1}, {4, 1}}, {{FTavlaBoard::Across(6), 2}, {FTavlaBoard::Across(3), 2}}, 0, 0);
	TestEqual(TEXT("both dice can be used"), Order.Longest(Me, {4, 1}), 2);
	Order.Steps(Me, {4, 1}, Steps);
	TestTrue(TEXT("10 to 9 with the 1 is offered"), Has(Steps, 10, 9));
	for (const FTavlaStep& Step : Steps)
	{
		FTavlaBoard After = Order;
		After.Apply(Me, Step);
		FTavlaDice Rest = {4, 1};
		Rest.RemoveSingle(Step.Die);
		TestEqual(FString::Printf(TEXT("after %d to %d the other die can still be used"), Step.From, Step.To), After.Longest(Me, Rest), 1);
	}

	// Doubles: four steps
	TestEqual(TEXT("four 3s from the start"), FTavlaBoard::Start().Longest(Me, {3, 3, 3, 3}), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaGamesTest, "Newroz.Tavla.Games", TavlaTest::Flags)
bool FTavlaGamesTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	// Whole games, the rival's chooser playing both sides, with the rules checked the slow way at every turn
	int32 Longest = 0;
	int32 Total = 0;
	int32 Wins[2] = {};
	int32 Mars = 0;
	int32 Hits = 0;
	int32 Passes = 0;
	int32 Compared = 0;
	const int32 Games = 60;
	for (int32 Seed = 1; Seed <= Games; ++Seed)
	{
		FTavlaGame Game(Seed);
		int32 Guard = 0;
		while (Game.Phase() != ETavlaPhase::Over && ++Guard < 2000)
		{
			if (Game.Phase() == ETavlaPhase::Rolling)
			{
				Game.Roll();
				Passes += Game.Blocked();
				continue;
			}
			const ETavlaSide Side = Game.Turn();
			const int32 Fast = Game.Board().Longest(Side, Game.Left());
			if (Fast != SlowLongest(Game.Board(), Side, Game.Left()))
			{
				AddError(FString::Printf(TEXT("seed %d turn %d: the quick count of usable dice (%d) differs from the slow one"), Seed, Game.Turns(), Fast));
				return false;
			}
			if (Seed <= 12)
			{
				// The turns offered to the chooser end in exactly the positions the slow search finds
				TArray<FTavlaTurn> Offered;
				Game.Board().Turns(Side, Game.Left(), Offered);
				TSet<FTavlaBoard> Quick;
				for (const FTavlaTurn& One : Offered)
				{
					FTavlaBoard End = Game.Board();
					for (const FTavlaStep& Step : One)
					{
						End.Apply(Side, Step);
					}
					Quick.Add(End);
				}
				TSet<FTavlaBoard> Slow;
				SlowEnds(Game.Board(), Side, Game.Left(), Slow);
				++Compared;
				if (Quick.Num() != Offered.Num() || Quick.Num() != Slow.Num() || !Quick.Includes(Slow))
				{
					AddError(FString::Printf(TEXT("seed %d turn %d: %d turns offered, %d different ends, the slow search finds %d"), Seed, Game.Turns(), Offered.Num(), Quick.Num(), Slow.Num()));
					return false;
				}
			}
			const FTavlaTurn Turn = Game.Choose();
			if (Turn.Num() != Fast)
			{
				AddError(FString::Printf(TEXT("seed %d turn %d: the chosen turn uses %d dice, %d can be used"), Seed, Game.Turns(), Turn.Num(), Fast));
				return false;
			}
			for (const FTavlaStep& Step : Turn)
			{
				Hits += Step.bHit;
				if (!Game.Play(Step))
				{
					AddError(FString::Printf(TEXT("seed %d turn %d: step %d to %d with the %d was refused"), Seed, Game.Turns(), Step.From, Step.To, Step.Die));
					return false;
				}
				const FString Wrong = Broken(Game.Board());
				if (!Wrong.IsEmpty())
				{
					AddError(FString::Printf(TEXT("seed %d turn %d: %s"), Seed, Game.Turns(), *Wrong));
					return false;
				}
			}
		}
		if (Game.Phase() != ETavlaPhase::Over)
		{
			AddError(FString::Printf(TEXT("seed %d: no winner after %d turns"), Seed, Game.Turns()));
			return false;
		}
		const ETavlaSide Winner = Game.Board().Won(Me) ? Me : Them;
		++Wins[int32(Winner)];
		Mars += Game.Board().Mars(Winner);
		Longest = FMath::Max(Longest, Game.Turns());
		Total += Game.Turns();
	}
	AddInfo(FString::Printf(TEXT("%d games: %d and %d wins, %d mars, %d hits, %d lost rolls, %d turns on average, %d at most; %d turns compared with the slow search"), Games, Wins[0], Wins[1], Mars, Hits, Passes, Total / Games, Longest, Compared));
	TestTrue(TEXT("both sides win some"), Wins[0] > 0 && Wins[1] > 0);
	TestTrue(TEXT("checkers get hit"), Hits > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaChooserTest, "Newroz.Tavla.Chooser", TavlaTest::Flags)
bool FTavlaChooserTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	// Takes the win when it is there
	FTavlaGame Game(1);
	Game.Set(TavlaTest::Board({{6, 5}}, {{2, 1}, {1, 1}}), Them, {2, 1});
	FTavlaTurn Turn = Game.Choose();
	for (const FTavlaStep& Step : Turn)
	{
		Game.Play(Step);
	}
	TestTrue(TEXT("bears off its last two"), Game.Board().Won(Them));

	// Hits a lone checker and covers its own rather than leaving two exposed
	Game.Set(TavlaTest::Board({{FTavlaBoard::Across(8), 1}, {6, 5}, {5, 5}}, {{13, 2}, {11, 1}, {6, 5}}), Them, {5, 3});
	Turn = Game.Choose();
	TestTrue(TEXT("hits the lone checker on its 8"), Turn.ContainsByPredicate([](const FTavlaStep& Step) { return Step.To == 8 && Step.bHit; }));

	// One doubles turn from the start is chosen in good time
	Game.Set(FTavlaBoard::Start(), Them, {2, 2, 2, 2});
	const double Began = FPlatformTime::Seconds();
	Turn = Game.Choose();
	const double Took = FPlatformTime::Seconds() - Began;
	AddInfo(FString::Printf(TEXT("choosing a turn of four 2s from the start took %.1f ms"), Took * 1000.0));
	TestEqual(TEXT("uses all four"), Turn.Num(), 4);
	TestTrue(TEXT("in under a quarter of a second"), Took < 0.25);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaTableTest, "Newroz.Tavla.Table", TavlaTest::Flags)
bool FTavlaTableTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	// A press on any checker is read as the place that checker lies on, for both sides and every depth of pile
	for (int32 Place = 0; Place <= FTavlaBoard::Bar; ++Place)
	{
		for (int32 Index = 0; Index < FTavlaBoard::Checkers; ++Index)
		{
			const FVector Mine = ATavlaTable::Slot(Me, Place, Index);
			const FVector Theirs = ATavlaTable::Slot(Them, Place, Index);
			const bool bPoint = Place >= 1 && Place <= FTavlaBoard::Points;
			TestEqual(FString::Printf(TEXT("my checker %d on %d"), Index, Place), ATavlaTable::Pick(FVector2D(Mine.Y, Mine.X)), Place);
			TestEqual(FString::Printf(TEXT("their checker %d on %d"), Index, Place), ATavlaTable::Pick(FVector2D(Theirs.Y, Theirs.X)), bPoint ? FTavlaBoard::Across(Place) : Place);
		}
	}
	// No two checkers of a full point, a full bar or a full tray lie in the same spot
	for (int32 Place = 0; Place <= FTavlaBoard::Bar; ++Place)
	{
		for (int32 One = 0; One < FTavlaBoard::Checkers; ++One)
		{
			for (int32 Two = One + 1; Two < FTavlaBoard::Checkers; ++Two)
			{
				const double Apart = FVector::Dist(ATavlaTable::Slot(Me, Place, One), ATavlaTable::Slot(Me, Place, Two));
				if (Apart < 1.0)
				{
					AddError(FString::Printf(TEXT("checkers %d and %d on %d lie %.2f cm apart"), One, Two, Place, Apart));
				}
			}
		}
	}
	TestEqual(TEXT("off the board"), ATavlaTable::Pick(FVector2D(0, 80)), int32(INDEX_NONE));
	TestEqual(TEXT("beside the board"), ATavlaTable::Pick(FVector2D(-70, 0)), int32(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTavlaPressTest, "Newroz.Tavla.Press", TavlaTest::Flags)
bool FTavlaPressTest::RunTest(const FString&)
{
	using namespace TavlaTest;
	// 6 to 4 is offered first, and 4 is also where the other move starts
	FTavlaGame Game(1);
	Game.Set(TavlaTest::Board({{6, 1}, {4, 4}}, {{24, 2}}), Me, {2, 2, 2, 2});
	TArray<FTavlaStep> Allowed;
	Game.Steps(Allowed);
	Allowed.Sort([](const FTavlaStep& One, const FTavlaStep& Two) { return One.From != Two.From ? One.From > Two.From : One.Die > Two.Die; });
	TestEqual(TEXT("moves to choose from"), Allowed.Num(), 2);
	if (Allowed.Num() != 2)
	{
		return false;
	}

	int32 Cursor = 0;
	bool bPicked = false;
	TestFalse(TEXT("a press on 4 picks the checker there, it does not play 6 to 4"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 4));
	TestEqual(TEXT("the step chosen then starts on 4"), int32(Allowed[Cursor].From), 4);
	TestTrue(TEXT("a press on 2 plays it"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 2));

	Cursor = 0;
	bPicked = false;
	TestFalse(TEXT("a press on 6 picks its checker"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 6));
	TestEqual(TEXT("the step chosen then starts on 6"), int32(Allowed[Cursor].From), 6);
	TestTrue(TEXT("and a press on 4 plays 6 to 4"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 4));

	// A checker with two dice to choose from: pressing it, as the hint says, then either place it can reach
	for (const int32 Die : {6, 5})
	{
		Game.Set(TavlaTest::Board({{13, 1}}, {{24, 2}}), Me, {6, 5});
		Game.Steps(Allowed);
		Allowed.Sort([](const FTavlaStep& One, const FTavlaStep& Two) { return One.From != Two.From ? One.From > Two.From : One.Die > Two.Die; });
		Cursor = 0;
		bPicked = false;
		TestEqual(TEXT("two dice for the one checker"), Allowed.Num(), 2);
		TestFalse(TEXT("a press on the checker offered plays nothing"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 13));
		TestTrue(FString::Printf(TEXT("then a press %d away plays"), Die), ATavlaTable::Answer(Allowed, Cursor, bPicked, 13 - Die));
		TestEqual(FString::Printf(TEXT("and it is the %d that is played"), Die), Allowed.IsValidIndex(Cursor) ? int32(Allowed[Cursor].Die) : 0, Die);
	}

	// Put down again by a second press, the checker no longer claims a point another move starts from
	Game.Set(TavlaTest::Board({{6, 1}, {4, 4}}, {{24, 2}}), Me, {2, 2, 2, 2});
	Game.Steps(Allowed);
	Allowed.Sort([](const FTavlaStep& One, const FTavlaStep& Two) { return One.From != Two.From ? One.From > Two.From : One.Die > Two.Die; });
	Cursor = 0;
	bPicked = false;
	TestFalse(TEXT("picking the 6 up plays nothing"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 6));
	TestTrue(TEXT("it is in hand"), bPicked);
	TestFalse(TEXT("pressing it again plays nothing"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 6));
	TestFalse(TEXT("and puts it down"), bPicked);
	TestFalse(TEXT("then a press on the 4 picks a checker there"), ATavlaTable::Answer(Allowed, Cursor, bPicked, 4));
	TestEqual(TEXT("the one on the 4"), Allowed.IsValidIndex(Cursor) ? int32(Allowed[Cursor].From) : 0, 4);

	// Where the offered step ends on a point nothing starts from, one press plays it
	Game.Set(TavlaTest::Board({{6, 1}}, {{24, 2}}), Me, {2, 1});
	Game.Steps(Allowed);
	Cursor = 0;
	bPicked = false;
	TestTrue(TEXT("a press on the offered step's end plays it"), Allowed.Num() > 0 && ATavlaTable::Answer(Allowed, Cursor, bPicked, Allowed[0].To));
	TestFalse(TEXT("a press beside the board does nothing"), ATavlaTable::Answer(Allowed, Cursor, bPicked, int32(INDEX_NONE)));
	return true;
}

#endif
