#include "Network/RealmSessionService.h"

#include "Kismet/GameplayStatics.h"

bool FRealmSessionRoom::Compatible() const
{
	return RulesVersion == RealmLanRulesVersion && ContentRevision == RealmContentRevision
		&& MaxSeats >= 2 && MaxSeats <= MaxRealmSeats;
}

bool FRealmSessionFlow::Begin(ERealmSessionAction Operation)
{
	using E = ERealmSessionAction;
	if (Operation == E::Leave ? Current == E::Leave
		: Current != E::Idle || (Operation != E::Find && Operation != E::Host && Operation != E::Join))
	{
		return false;
	}
	Current = Operation;
	return true;
}

bool FRealmSessionFlow::Finish(ERealmSessionAction Operation, bool bSuccess)
{
	using E = ERealmSessionAction;
	if (Current != Operation || Current == E::Idle || Current == E::Room)
	{
		return false;
	}
	Current = bSuccess && (Operation == E::Join || Operation == E::Host) ? E::Room : E::Idle;
	return true;
}

bool FRealmSessionFlow::Accepts(const FString& Options)
{
	return UGameplayStatics::ParseOption(Options, TEXT("GORRules")) == FString::FromInt(RealmLanRulesVersion)
		&& UGameplayStatics::ParseOption(Options, TEXT("GORContent")) == FString::FromInt(RealmContentRevision);
}

FString FRealmSessionFlow::Endpoint(const FString& Input)
{
	const FString Trimmed = Input.TrimStartAndEnd();
	FString Host;
	FString Port;
	if (!Trimmed.Split(TEXT(":"), &Host, &Port))
	{
		Host = Trimmed;
		Port = TEXT("7777");
	}
	auto Decimal = [](const FString& Part, int32 Length, int32 Maximum)
	{
		if (Part.IsEmpty() || Part.Len() > Length)
		{
			return false;
		}
		for (TCHAR Character : Part)
		{
			if (Character < '0' || Character > '9')
			{
				return false;
			}
		}
		return FCString::Atoi(*Part) <= Maximum;
	};
	TArray<FString> Bytes;
	if (!Decimal(Port, 5, 65535) || FCString::Atoi(*Port) == 0 || Host.ParseIntoArray(Bytes, TEXT("."), false) != 4)
	{
		return {};
	}
	for (FString& Byte : Bytes)
	{
		if (!Decimal(Byte, 3, 255))
		{
			return {};
		}
		Byte = FString::FromInt(FCString::Atoi(*Byte));
	}
	return FString::Join(Bytes, TEXT(".")) + TEXT(":") + FString::FromInt(FCString::Atoi(*Port));
}
