#include "Commands/RealmOrder.h"

FString RealmOrderMessage(ERealmOrderResult Result, ERealmOrderKind Kind)
{
	switch (Result)
	{
	case ERealmOrderResult::Inactive: return TEXT("当前不能下令");
	case ERealmOrderResult::Replay: return TEXT("指令已处理");
	case ERealmOrderResult::InvalidSource: return TEXT("请选择可指挥的单位");
	case ERealmOrderResult::InvalidTarget: return TEXT("目标不可用");
	case ERealmOrderResult::InvalidDestination: return TEXT("目的地不可用");
	case ERealmOrderResult::InvalidKind: return TEXT("暂不支持此指令");
	case ERealmOrderResult::Accepted: break;
	default: return TEXT("指令未执行");
	}
	switch (Kind)
	{
	case ERealmOrderKind::Move: return TEXT("移动");
	case ERealmOrderKind::AttackMove: return TEXT("攻击移动");
	case ERealmOrderKind::Attack: return TEXT("攻击目标");
	case ERealmOrderKind::Guard: return TEXT("原地警戒");
	case ERealmOrderKind::Stop: return TEXT("停止");
	case ERealmOrderKind::Rally: return TEXT("设置集结点");
	case ERealmOrderKind::Interact: return TEXT("前往设施");
	default: return TEXT("未知指令");
	}
}
