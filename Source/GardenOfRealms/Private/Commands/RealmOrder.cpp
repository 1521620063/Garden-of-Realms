#include "Commands/RealmOrder.h"

#include "Buildings/RealmPlacement.h"

FString RealmOrderMessage(ERealmOrderResult Result, ERealmOrderKind Kind)
{
	switch (Result)
	{
	case ERealmOrderResult::Inactive: return TEXT("当前不能下令");
	case ERealmOrderResult::Replay: return TEXT("指令已处理");
	case ERealmOrderResult::InvalidSource: return TEXT("请选择可指挥的单位");
	case ERealmOrderResult::InvalidTarget: return TEXT("目标不可用");
	case ERealmOrderResult::ProtectedExit: return FRealmPlacement::Message(ERealmPlacementResult::ProtectedExit);
	case ERealmOrderResult::ProtectedRoad: return FRealmPlacement::Message(ERealmPlacementResult::ProtectedRoad);
	case ERealmOrderResult::InvalidDestination: return TEXT("目的地不可用");
	case ERealmOrderResult::InvalidKind: return TEXT("暂不支持此指令");
	case ERealmOrderResult::InsufficientElements: return TEXT("元素不足");
	case ERealmOrderResult::NoSoulTower: return TEXT("需要守名塔");
	case ERealmOrderResult::NoStoredSoul: return TEXT("没有可重塑的魂灯记录");
	case ERealmOrderResult::NoPopulation: return TEXT("人口不足");
	case ERealmOrderResult::Charging: return TEXT("技能尚未充能");
	case ERealmOrderResult::Pending: return TEXT("等待房主确认");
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
	case ERealmOrderKind::Build: return TEXT("开始施工");
	case ERealmOrderKind::CancelConstruction: return TEXT("取消施工");
	case ERealmOrderKind::Produce: return TEXT("加入生产队列");
	case ERealmOrderKind::ToggleRepair: return TEXT("切换维修");
	case ERealmOrderKind::CancelProduction: return TEXT("取消生产");
	case ERealmOrderKind::Ability: return TEXT("执行技能");
	case ERealmOrderKind::Interact: return TEXT("前往设施");
	default: return TEXT("未知指令");
	}
}
