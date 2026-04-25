#include "UE5Tool2TexNameUtils.h"

#include "Containers/Set.h"

namespace UE5Tool2TexNameUtils
{
	const TSet<FString> PrefixTokens =
	{
		TEXT("t"),
		TEXT("tx"),
		TEXT("tex"),
		TEXT("texture"),
		TEXT("m"),
		TEXT("mi"),
		TEXT("mat"),
		TEXT("inst"),
		TEXT("sm"),
		TEXT("sk")
	};

	const TSet<FString> GenericTrailingTokens =
	{
		TEXT("tex"),
		TEXT("texture"),
		TEXT("map"),
		TEXT("maps"),
		TEXT("packed"),
		TEXT("mask"),
		TEXT("masks"),
		TEXT("srgb"),
		TEXT("lin"),
		TEXT("linear"),
		TEXT("copy"),
		TEXT("t1"),
		TEXT("t2")
	};

	bool IsLowercaseWord(const FString& InToken)
	{
		bool bSawLetter = false;
		for (const TCHAR Character : InToken)
		{
			if (FChar::IsAlpha(Character))
			{
				bSawLetter = true;
				if (!FChar::IsLower(Character))
				{
					return false;
				}
			}
		}
		return bSawLetter;
	}

	FString NormalizeToken(const FString& InToken)
	{
		FString Result;
		Result.Reserve(InToken.Len());
		for (const TCHAR Character : InToken)
		{
			if (FChar::IsAlnum(Character))
			{
				Result.AppendChar(FChar::ToLower(Character));
			}
		}
		return Result;
	}

	FString CollapseAdjacentCharacters(const FString& InToken)
	{
		FString Result;
		Result.Reserve(InToken.Len());

		TCHAR PreviousCharacter = 0;
		for (const TCHAR Character : InToken)
		{
			if (Character != PreviousCharacter)
			{
				Result.AppendChar(Character);
				PreviousCharacter = Character;
			}
		}

		return Result;
	}

	FString MakeLooseAliasKey(const FString& InToken)
	{
		const FString Collapsed = CollapseAdjacentCharacters(InToken);

		FString Result;
		Result.Reserve(Collapsed.Len());
		for (const TCHAR Character : Collapsed)
		{
			if (Character != TEXT('a')
				&& Character != TEXT('e')
				&& Character != TEXT('i')
				&& Character != TEXT('o')
				&& Character != TEXT('u'))
			{
				Result.AppendChar(Character);
			}
		}

		return Result;
	}
}

FUE5Tool2TexNameInfo FUE5Tool2TexNameUtils::AnalyzeAssetName(const FString& AssetName)
{
	TArray<FString> OriginalTokens;
	TArray<FString> NormalizedTokens;
	TokenizeName(AssetName, OriginalTokens, NormalizedTokens);

	while (NormalizedTokens.Num() > 0 && IsKnownPrefix(NormalizedTokens[0]))
	{
		OriginalTokens.RemoveAt(0);
		NormalizedTokens.RemoveAt(0);
	}

	while (NormalizedTokens.Num() > 0 && IsGenericTrailingToken(NormalizedTokens.Last()))
	{
		OriginalTokens.RemoveAt(OriginalTokens.Num() - 1);
		NormalizedTokens.RemoveAt(NormalizedTokens.Num() - 1);
	}

	FUE5Tool2TexNameInfo Result;
	TryConsumeSemanticSuffix(OriginalTokens, NormalizedTokens, Result.Semantic, Result.PackedLayout, Result.MatchPriority);

	while (NormalizedTokens.Num() > 0 && IsGenericTrailingToken(NormalizedTokens.Last()))
	{
		OriginalTokens.RemoveAt(OriginalTokens.Num() - 1);
		NormalizedTokens.RemoveAt(NormalizedTokens.Num() - 1);
	}

	Result.CoreName = BuildCoreName(OriginalTokens);
	if (Result.CoreName.IsEmpty())
	{
		Result.CoreName = TEXT("Texture");
	}
	Result.CoreKey = Result.CoreName.ToLower();
	return Result;
}

FString FUE5Tool2TexNameUtils::NormalizeContentPath(const FString& InPath)
{
	FString Path = InPath;
	Path.TrimStartAndEndInline();
	Path.ReplaceInline(TEXT("\\"), TEXT("/"));

	if (Path.StartsWith(TEXT("/All/"), ESearchCase::IgnoreCase))
	{
		Path.RightChopInline(4, EAllowShrinking::No);
	}
	else if (Path.Equals(TEXT("/All"), ESearchCase::IgnoreCase))
	{
		return TEXT("/Game");
	}
	else if (Path.StartsWith(TEXT("All/"), ESearchCase::IgnoreCase))
	{
		Path.RightChopInline(3, EAllowShrinking::No);
	}

	while (Path.EndsWith(TEXT("/")) && Path.Len() > 1)
	{
		Path.LeftChopInline(1, EAllowShrinking::No);
	}

	if (Path.IsEmpty())
	{
		return TEXT("/Game");
	}

	if (!Path.StartsWith(TEXT("/")))
	{
		if (Path.StartsWith(TEXT("Game/"), ESearchCase::IgnoreCase))
		{
			Path = TEXT("/") + Path;
		}
		else
		{
			Path = TEXT("/Game/") + Path;
		}
	}

	return Path;
}

FString FUE5Tool2TexNameUtils::MakeIndexedPrefix(const FString& CoreName, const int32 UniqueIndex)
{
	return FString::Printf(TEXT("%s_%02d"), *CoreName, UniqueIndex);
}

void FUE5Tool2TexNameUtils::TokenizeName(const FString& AssetName, TArray<FString>& OutOriginalTokens, TArray<FString>& OutNormalizedTokens)
{
	FString CurrentToken;
	for (const TCHAR Character : AssetName)
	{
		if (FChar::IsAlnum(Character))
		{
			CurrentToken.AppendChar(Character);
		}
		else if (!CurrentToken.IsEmpty())
		{
			OutOriginalTokens.Add(CurrentToken);
			OutNormalizedTokens.Add(UE5Tool2TexNameUtils::NormalizeToken(CurrentToken));
			CurrentToken.Empty();
		}
	}

	if (!CurrentToken.IsEmpty())
	{
		OutOriginalTokens.Add(CurrentToken);
		OutNormalizedTokens.Add(UE5Tool2TexNameUtils::NormalizeToken(CurrentToken));
	}
}

bool FUE5Tool2TexNameUtils::IsKnownPrefix(const FString& NormalizedToken)
{
	return UE5Tool2TexNameUtils::PrefixTokens.Contains(NormalizedToken);
}

bool FUE5Tool2TexNameUtils::IsGenericTrailingToken(const FString& NormalizedToken)
{
	if (UE5Tool2TexNameUtils::GenericTrailingTokens.Contains(NormalizedToken))
	{
		return true;
	}

	if (NormalizedToken.Len() > 1 && NormalizedToken.EndsWith(TEXT("k")))
	{
		bool bAllDigits = true;
		for (int32 Index = 0; Index < NormalizedToken.Len() - 1; ++Index)
		{
			if (!FChar::IsDigit(NormalizedToken[Index]))
			{
				bAllDigits = false;
				break;
			}
		}
		if (bAllDigits)
		{
			return true;
		}
	}

	bool bAllDigits = NormalizedToken.Len() > 0;
	for (const TCHAR Character : NormalizedToken)
	{
		if (!FChar::IsDigit(Character))
		{
			bAllDigits = false;
			break;
		}
	}

	return bAllDigits;
}

bool FUE5Tool2TexNameUtils::TryConsumeSemanticSuffix(
	TArray<FString>& InOutOriginalTokens,
	TArray<FString>& InOutNormalizedTokens,
	EUE5Tool2TexSemantic& OutSemantic,
	EUE5Tool2TexPackedLayout& OutPackedLayout,
	int32& OutPriority)
{
	struct FAliasMatch
	{
		EUE5Tool2TexSemantic Semantic = EUE5Tool2TexSemantic::Unknown;
		EUE5Tool2TexPackedLayout PackedLayout = EUE5Tool2TexPackedLayout::Unknown;
		int32 Priority = 0;
	};

	static const TMap<FString, FAliasMatch> AliasMap =
	{
		{ TEXT("diffuse"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 90 } },
		{ TEXT("diff"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 80 } },
		{ TEXT("basecolor"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("basecolour"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("baseclr"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 92 } },
		{ TEXT("bsclr"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 88 } },
		{ TEXT("albedo"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 95 } },
		{ TEXT("alb"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 90 } },
		{ TEXT("bo"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 92 } },
		{ TEXT("color"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 75 } },
		{ TEXT("colour"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 75 } },
		{ TEXT("col"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 70 } },
		{ TEXT("d"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 60 } },
		{ TEXT("bc"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 70 } },
		{ TEXT("normal"), { EUE5Tool2TexSemantic::Normal, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("n"), { EUE5Tool2TexSemantic::Normal, EUE5Tool2TexPackedLayout::Unknown, 70 } },
		{ TEXT("nrm"), { EUE5Tool2TexSemantic::Normal, EUE5Tool2TexPackedLayout::Unknown, 90 } },
		{ TEXT("nor"), { EUE5Tool2TexSemantic::Normal, EUE5Tool2TexPackedLayout::Unknown, 80 } },
		{ TEXT("orn"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::OrmLike, 100 } },
		{ TEXT("orm"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::OrmLike, 100 } },
		{ TEXT("occlusionroughnessmetallic"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::OrmLike, 100 } },
		{ TEXT("oclusionroughnessmetallic"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::OrmLike, 98 } },
		{ TEXT("rma"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::RmaLike, 100 } },
		{ TEXT("mra"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::MraLike, 100 } },
		{ TEXT("metallicroughnessao"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::MraLike, 100 } },
		{ TEXT("metallicroughnessocclusion"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::MraLike, 100 } },
		{ TEXT("emissive"), { EUE5Tool2TexSemantic::Emissive, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("emmisive"), { EUE5Tool2TexSemantic::Emissive, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("emm"), { EUE5Tool2TexSemantic::Emissive, EUE5Tool2TexPackedLayout::Unknown, 95 } },
		{ TEXT("e"), { EUE5Tool2TexSemantic::Emissive, EUE5Tool2TexPackedLayout::Unknown, 55 } },
		{ TEXT("roughness"), { EUE5Tool2TexSemantic::Roughness, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("roughnes"), { EUE5Tool2TexSemantic::Roughness, EUE5Tool2TexPackedLayout::Unknown, 96 } },
		{ TEXT("rough"), { EUE5Tool2TexSemantic::Roughness, EUE5Tool2TexPackedLayout::Unknown, 90 } },
		{ TEXT("r"), { EUE5Tool2TexSemantic::Roughness, EUE5Tool2TexPackedLayout::Unknown, 60 } },
		{ TEXT("metallic"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("metalic"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 96 } },
		{ TEXT("matalic"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 94 } },
		{ TEXT("metal"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 90 } },
		{ TEXT("m"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 60 } },
		{ TEXT("ao"), { EUE5Tool2TexSemantic::AmbientOcclusion, EUE5Tool2TexPackedLayout::Unknown, 95 } },
		{ TEXT("ambientocclusion"), { EUE5Tool2TexSemantic::AmbientOcclusion, EUE5Tool2TexPackedLayout::Unknown, 100 } },
		{ TEXT("occlusion"), { EUE5Tool2TexSemantic::AmbientOcclusion, EUE5Tool2TexPackedLayout::Unknown, 90 } }
	};

	static const TMap<FString, FAliasMatch> LooseAliasMap =
	{
		{ TEXT("bsclr"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 82 } },
		{ TEXT("lbd"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 80 } },
		{ TEXT("clr"), { EUE5Tool2TexSemantic::BaseColor, EUE5Tool2TexPackedLayout::Unknown, 62 } },
		{ TEXT("nrm"), { EUE5Tool2TexSemantic::Normal, EUE5Tool2TexPackedLayout::Unknown, 82 } },
		{ TEXT("clsnrghnsmtlc"), { EUE5Tool2TexSemantic::Packed, EUE5Tool2TexPackedLayout::OrmLike, 92 } },
		{ TEXT("rghns"), { EUE5Tool2TexSemantic::Roughness, EUE5Tool2TexPackedLayout::Unknown, 84 } },
		{ TEXT("mtlc"), { EUE5Tool2TexSemantic::Metallic, EUE5Tool2TexPackedLayout::Unknown, 82 } },
		{ TEXT("msv"), { EUE5Tool2TexSemantic::Emissive, EUE5Tool2TexPackedLayout::Unknown, 80 } }
	};

	for (int32 Span = FMath::Min(4, InOutNormalizedTokens.Num()); Span >= 1; --Span)
	{
		FString Joined;
		bool bHasSingleCharacterToken = false;
		for (int32 TokenIndex = InOutNormalizedTokens.Num() - Span; TokenIndex < InOutNormalizedTokens.Num(); ++TokenIndex)
		{
			Joined += InOutNormalizedTokens[TokenIndex];
			bHasSingleCharacterToken |= InOutNormalizedTokens[TokenIndex].Len() <= 1;
		}

		if (const FAliasMatch* Match = AliasMap.Find(Joined))
		{
			OutSemantic = Match->Semantic;
			OutPackedLayout = Match->PackedLayout;
			OutPriority = Match->Priority;
			InOutOriginalTokens.RemoveAt(InOutOriginalTokens.Num() - Span, Span);
			InOutNormalizedTokens.RemoveAt(InOutNormalizedTokens.Num() - Span, Span);
			return true;
		}

		if (!bHasSingleCharacterToken)
		{
			if (const FAliasMatch* LooseMatch = LooseAliasMap.Find(UE5Tool2TexNameUtils::MakeLooseAliasKey(Joined)))
			{
				OutSemantic = LooseMatch->Semantic;
				OutPackedLayout = LooseMatch->PackedLayout;
				OutPriority = LooseMatch->Priority;
				InOutOriginalTokens.RemoveAt(InOutOriginalTokens.Num() - Span, Span);
				InOutNormalizedTokens.RemoveAt(InOutNormalizedTokens.Num() - Span, Span);
				return true;
			}
		}
	}

	OutSemantic = EUE5Tool2TexSemantic::Unknown;
	OutPackedLayout = EUE5Tool2TexPackedLayout::Unknown;
	OutPriority = 0;
	return false;
}

FString FUE5Tool2TexNameUtils::BuildCoreName(const TArray<FString>& Tokens)
{
	TArray<FString> CleanTokens;
	for (const FString& Token : Tokens)
	{
		const FString Sanitized = SanitizeAssetToken(Token);
		if (Sanitized.IsEmpty())
		{
			continue;
		}

		if (UE5Tool2TexNameUtils::IsLowercaseWord(Sanitized))
		{
			FString Readable = Sanitized;
			Readable[0] = FChar::ToUpper(Readable[0]);
			CleanTokens.Add(Readable);
		}
		else
		{
			CleanTokens.Add(Sanitized);
		}
	}

	return FString::Join(CleanTokens, TEXT("_"));
}

FString FUE5Tool2TexNameUtils::SanitizeAssetToken(const FString& InToken)
{
	FString Result;
	Result.Reserve(InToken.Len());
	for (const TCHAR Character : InToken)
	{
		if (FChar::IsAlnum(Character))
		{
			Result.AppendChar(Character);
		}
	}
	return Result;
}
