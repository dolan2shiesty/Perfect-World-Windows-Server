#include "../clstab.h"
#include "../world.h"
#include "../actobject.h"
#include "../item_list.h"
#include "item_townscroll.h"
#include "../clstab.h"
#include "../playertemplate.h"
#include "../player_imp.h"
#include "../cooldowncfg.h"
#include "../config.h"
#include <arandomgen.h>

DEFINE_SUBSTANCE(townscroll_item,item_body,CLS_ITEM_TOWNSCROLL)
DEFINE_SUBSTANCE(townscroll2_item,item_body,CLS_ITEM_TOWNSCROLL2)


#define GLOBAL_TOWNSCROLL_ID 19812
#define GLOBAL_TOWNSCROLL_ID2 63533
#define GLOBAL_TOWNSCROLL_ID3 63534
int
townscroll_item::OnUse(item::LOCATION l,gactive_imp * imp,size_t count)
{
	gplayer_imp * pImp = (gplayer_imp * )imp;
	if(pImp->GetPlayerState() == gplayer_imp::PLAYER_STATE_BIND)
	{
		pImp->_runner->error_message(S2C::ERR_USE_ITEM_FAILED);
		return -1;
	}
	
	if(!pImp->CheckCoolDown(COOLDOWN_INDEX_TOWN_SCROLL))
	{
		pImp->_runner->error_message(S2C::ERR_OBJECT_IS_COOLING);
		return -1;
	}
	pImp->SetCoolDown(COOLDOWN_INDEX_TOWN_SCROLL,TOWN_SCROLL_COOLDOWN_TIME);
	//开始使用		
	if(((gplayer_imp*)pImp)->ReturnToTown())
	{
		return 1;
	}
	pImp->_runner->error_message(S2C::ERR_CANNOT_USE_ITEM);
	return -1;
}

int     
townscroll2_item::OnUse(item::LOCATION , int, gactive_imp* imp,const char * arg, size_t arg_size)
{       
	if(arg_size != sizeof(int)) return -1;
	gplayer_imp * pImp = (gplayer_imp *)imp;
	if(pImp->GetPlayerState() == gplayer_imp::PLAYER_STATE_BIND)
	{
		pImp->_runner->error_message(S2C::ERR_USE_ITEM_FAILED);
		return -1;
	}

	if(pImp->IsCombatState())
	{
		pImp->_runner->error_message(S2C::ERR_INVALID_OPERATION_IN_COMBAT);
		return -1;
	}
	if(!pImp->CheckCoolDown(COOLDOWN_INDEX_TOWN_SCROLL))
	{
		pImp->_runner->error_message(S2C::ERR_OBJECT_IS_COOLING);
		return -1;
	}


	int waypoint = (*(int*)arg) & 0xFFFF;

	/*bool globalteleport = _tid == GLOBAL_TOWNSCROLL_ID || GLOBAL_TOWNSCROLL_ID2 || GLOBAL_TOWNSCROLL_ID3;*/

	if(!pImp->IsWaypointActived(waypoint) ||  !pImp->ReturnWaypoint(waypoint, false))
	{
		pImp->_runner->error_message(S2C::ERR_USE_ITEM_FAILED);
		return -1;
	}

	pImp->SetCoolDown(COOLDOWN_INDEX_TOWN_SCROLL,TOWN_SCROLL_COOLDOWN_TIME);

	// SET GLOBAL VARIABLE
	if (this->_tid == ITEM_TRANSMITSCROLL_ID1)
		return 0;

	return 1;
}

