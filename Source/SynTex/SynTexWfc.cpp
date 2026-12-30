#include "SynTexWfc.h"
#include "Containers/BitArray.h"

namespace
{
	constexpr double LargestDifference = 0.25;

	double Random(int32 X, int32 Y, int32 Seed)
	{
		const double Value = FMath::Sin(X * 127.1 + Y * 311.7 + Seed) * 43758.5453;
		return Value - FMath::FloorToDouble(Value);
	}

	TArray<FIntPoint> FindTiles(const FSynTexField& Pattern, int32 TileSize)
	{
		TArray<FIntPoint> Tiles;
		TSet<TArray<uint8>> Known;
		TArray<uint8> Pixels;
		for (int32 Y = 0; Y <= Pattern.Height - TileSize; ++Y)
		{
			for (int32 X = 0; X <= Pattern.Width - TileSize; ++X)
			{
				Pixels.Reset(TileSize * TileSize);
				for (int32 Index = 0; Index < TileSize * TileSize; ++Index)
				{
					Pixels.Add(uint8(FMath::RoundToInt32(Pattern.Get(X + Index % TileSize, Y + Index / TileSize) * 100.f)));
				}
				bool bKnown = false;
				Known.Add(Pixels, &bKnown);
				if (!bKnown)
				{
					Tiles.Emplace(X, Y);
				}
			}
		}
		return Tiles;
	}

	class FWave
	{
	public:
		FWave(const FSynTexField& InPattern, const TArray<FIntPoint>& InTiles, int32 InTileSize, int32 InCells)
			: Pattern(InPattern)
			, Tiles(InTiles)
			, TileSize(InTileSize)
			, Cells(InCells)
		{
			Options.Init(TBitArray<>(true, Tiles.Num()), Cells * Cells);
			Counts.Init(Tiles.Num(), Cells * Cells);
		}

		void Collapse(int32 Seed)
		{
			for (int32 Cell = FindNext(); Cell != INDEX_NONE; Cell = FindNext())
			{
				int32 Skip = FMath::FloorToInt32(Random(Cell % Cells, Cell / Cells, Seed) * Counts[Cell]);
				TConstSetBitIterator<> Choice(Options[Cell]);
				for (; Skip > 0; --Skip)
				{
					++Choice;
				}
				const int32 Tile = Choice.GetIndex();
				Options[Cell].Init(false, Tiles.Num());
				Options[Cell][Tile] = true;
				Counts[Cell] = 1;
				Propagate(Cell);
			}
		}

		FIntPoint GetTile(int32 Cell) const
		{
			return Tiles[Counts[Cell] > 0 ? Options[Cell].Find(true) : 0];
		}

	private:
		int32 FindNext() const
		{
			int32 Best = INDEX_NONE;
			for (int32 Cell = 0; Cell < Counts.Num(); ++Cell)
			{
				if (Counts[Cell] > 1 && (Best == INDEX_NONE || Counts[Cell] < Counts[Best]))
				{
					Best = Cell;
				}
			}
			return Best;
		}

		void Propagate(int32 First)
		{
			TArray<int32> Decided = { First };
			while (!Decided.IsEmpty())
			{
				int32 Cell;
				Decided.HeapPop(Cell);
				if (Counts[Cell] != 1)
				{
					continue;
				}
				const int32 Tile = Options[Cell].Find(true);
				auto Restrict = [&](int32 Neighbor, bool bRight)
				{
					const int32 Before = Counts[Neighbor];
					Options[Neighbor].CombineWithBitwiseAND(FindMatches(Tile, bRight), EBitwiseOperatorFlags::MaintainSize);
					Counts[Neighbor] = Options[Neighbor].CountSetBits();
					if (Counts[Neighbor] == 1 && Before != 1)
					{
						Decided.HeapPush(Neighbor);
					}
				};
				if (Cell % Cells + 1 < Cells)
				{
					Restrict(Cell + 1, true);
				}
				if (Cell / Cells + 1 < Cells)
				{
					Restrict(Cell + Cells, false);
				}
			}
		}

		const TBitArray<>& FindMatches(int32 Tile, bool bRight)
		{
			TMap<int32, TBitArray<>>& Cache = bRight ? RightMatches : DownMatches;
			if (const TBitArray<>* Known = Cache.Find(Tile))
			{
				return *Known;
			}
			TBitArray<> Matches(true, Tiles.Num());
			const FIntPoint From = Tiles[Tile];
			for (int32 Other = 0; Other < Tiles.Num(); ++Other)
			{
				const FIntPoint To = Tiles[Other];
				for (int32 Index = 0; Index < TileSize && Matches[Other]; ++Index)
				{
					const double A = bRight ? Pattern.Get(From.X + TileSize - 1, From.Y + Index) : Pattern.Get(From.X + Index, From.Y + TileSize - 1);
					const double B = bRight ? Pattern.Get(To.X, To.Y + Index) : Pattern.Get(To.X + Index, To.Y);
					Matches[Other] = FMath::Abs(A - B) <= LargestDifference;
				}
			}
			return Cache.Add(Tile, MoveTemp(Matches));
		}

		const FSynTexField& Pattern;
		const TArray<FIntPoint>& Tiles;
		const int32 TileSize;
		const int32 Cells;
		TArray<TBitArray<>> Options;
		TArray<int32> Counts;
		TMap<int32, TBitArray<>> RightMatches;
		TMap<int32, TBitArray<>> DownMatches;
	};
}

FSynTexField SynTexWfc::Generate(const FSynTexField& Pattern, int32 Size, int32 TileSize, int32 Seed)
{
	FSynTexField Result;
	Result.Width = Size;
	Result.Height = Size;
	Result.Values.Init(1.f, Size * Size);

	TileSize = FMath::Min3(TileSize, Size, FMath::Max(FMath::Min(Pattern.Width, Pattern.Height) / 2, 2));
	const TArray<FIntPoint> Tiles = FindTiles(Pattern, TileSize);
	if (Tiles.IsEmpty())
	{
		return Result;
	}

	const int32 Cells = Size / TileSize;
	FWave Wave(Pattern, Tiles, TileSize, Cells);
	Wave.Collapse(Seed);
	for (int32 Y = 0; Y < Cells * TileSize; ++Y)
	{
		for (int32 X = 0; X < Cells * TileSize; ++X)
		{
			const FIntPoint Tile = Wave.GetTile(Y / TileSize * Cells + X / TileSize);
			Result.Values[Y * Size + X] = Pattern.Get(Tile.X + X % TileSize, Tile.Y + Y % TileSize);
		}
	}
	return Result;
}
