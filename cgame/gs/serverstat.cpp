#include "actionlang.h"
#include "world.h"
#include "worldmanager.h"
#include "player_imp.h"
#include <stdio.h>
#include <stdlib.h>
#include <glog.h>

/*
 *	整个服务器参数的设置
 */

namespace GNET
{
void SetDoubleExp(unsigned char factor)
{
	//factor为经验调整比例的10倍，有效值为10，15，20 ... 100
	if(factor < 10 || factor > 100 || (factor%5) != 0) return;

	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]的双倍经验开关为(%s),经验调整比例是%f",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			factor>10?"On":"Off",
			factor/10.f);
	if(factor > 10)
	{
		world_manager::GetWorldParam().double_exp = true;	
		world_manager::SetDoubleExpFactor(factor/10.f);
	}
	else
	{
		world_manager::GetWorldParam().double_exp = false;	
		world_manager::SetDoubleExpFactor(1.f);
	}
}

void SetNoTrade(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]交易开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"Off":"On");
	world_manager::GetWorldParam().forbid_trade = blOn;	
}

void SetNoMail(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]邮件开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"Off":"On");
	world_manager::GetWorldParam().forbid_mail = blOn;	
}

void SetNoAuction(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]拍卖开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"Off":"On");
	world_manager::GetWorldParam().forbid_auction = blOn;	
}

void SetNoFaction(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]帮派开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"Off":"On");
	world_manager::GetWorldParam().forbid_faction = blOn;	
}

void SetDoubleMoney(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]双倍金钱开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"On":"Off");
	world_manager::GetWorldParam().double_money = blOn;	
}

void SetDoubleObject(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]双倍掉率开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"On":"Off");
	world_manager::GetWorldParam().double_drop = blOn;	
}


// pwserver "unstuck <roleid>": every gs gets the order; the one that has the
// player sends it to a safe place: the nearest town (the same point used to
// revive), else pwserver's fallback-pos in the main world
void UnstuckPlayer(int roleid)
{
	int index;
	gplayer *pPlayer = world_manager::GetInstance()->FindPlayer(roleid, index);
	if(!pPlayer) return;   // not on this gs
	spin_autolock keeper(pPlayer->spinlock);
	if(pPlayer->ID.id != roleid || !pPlayer->IsActived() || !pPlayer->imp) return;
	gplayer_imp *pImp = (gplayer_imp *)pPlayer->imp;

	A3DVECTOR pos;
	int tag = 0;
	const char *how = actlog_tr("cidade mais proxima");
	if(!world_manager::GetInstance()->GetTownPosition(pImp, pPlayer->pos, pos, tag) || tag <= 0)
	{
		float fx, fy, fz;
		const char *e = getenv("PW_FALLBACK_POS");
		if(!e || sscanf(e, "%f %f %f", &fx, &fy, &fz) != 3)
		{
			printf(actlog_tr("unstuck: roleid %d - sem cidade proxima e sem fallback-pos\n"), roleid);
			fflush(stdout);
			return;
		}
		pos = A3DVECTOR(fx, fy, fz);
		tag = 1;
		how = "fallback-pos";
	}
	if(tag == world_manager::GetWorldTag())
	{
		float h = pImp->_plane->GetHeightAt(pos.x, pos.z);
		if(pos.y < h) pos.y = h;   // same world: no height fix on the way
	}
	if(pImp->LongJump(pos, tag))
		printf(actlog_tr("unstuck: roleid %d enviado para %s (mundo %d, %.0f %.0f %.0f)\n"), roleid, how, tag, pos.x, pos.y, pos.z);
	else
		printf(actlog_tr("unstuck: roleid %d nao pode ser movido agora (morto, em combate ou ocupado?)\n"), roleid);
	fflush(stdout);
	GLog::log(GLOG_INFO, "GM: unstuck roleid %d -> tag %d (%f,%f,%f)", roleid, tag, pos.x, pos.y, pos.z);
}

// pwserver "tp <roleid> <map>": like unstuck, every gs gets the order and the one
// that has the player moves it to (x, y, z) of world 'tag' (pwserver picks a revive
// point of that map). In another world the destination raises a low y to the
// ground; a position outside that world is refused by PlaneSwitch
void TeleportPlayer(int roleid, int tag, int x, int y, int z, int flags)
{
	int index;
	gplayer *pPlayer = world_manager::GetInstance()->FindPlayer(roleid, index);
	if(!pPlayer) return;   // not on this gs
	spin_autolock keeper(pPlayer->spinlock);
	if(pPlayer->ID.id != roleid || !pPlayer->IsActived() || !pPlayer->imp) return;
	gplayer_imp *pImp = (gplayer_imp *)pPlayer->imp;

	A3DVECTOR pos((float)x, (float)y, (float)z);
	if(tag == world_manager::GetWorldTag())
	{
		if(!pImp->_plane->PosInWorld(pos))
		{
			printf(actlog_tr("tp: roleid %d - posicao fora do mapa %d\n"), roleid, tag);
			fflush(stdout);
			return;
		}
		float h = pImp->_plane->GetHeightAt(pos.x, pos.z);
		if(pos.y < h) pos.y = h;   // same world: no height fix on the way
	}
	bool sent;
	if((flags & 3) && tag != world_manager::GetWorldTag())
	{
		// battle map (1 = trickbattle, 2 = countrybattle): only a battle opens it;
		// a GM gets a GM-only plane
		if(!pImp->CheckGMPrivilege())
		{
			printf(actlog_tr("tp: roleid %d nao e GM - o mapa %d so abre com batalha ativa\n"), roleid, tag);
			fflush(stdout);
			return;
		}
		sent = pImp->LongJumpGMBattle(pos, tag);
	}
	else
		sent = pImp->LongJump(pos, tag);
	if(sent)
		printf(actlog_tr("tp: roleid %d enviado para o mundo %d (%d %d %d)\n"), roleid, tag, x, y, z);
	else
		printf(actlog_tr("tp: roleid %d nao pode ser movido (morto, em combate, ocupado, posicao fora do mapa ou, no Ceu/Inferno, cultivo abaixo de 20)\n"), roleid);
	fflush(stdout);
	GLog::log(GLOG_INFO, "GM: tp roleid %d -> tag %d (%d,%d,%d)", roleid, tag, x, y, z);
}

void SetDoubleSP(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]双倍元神开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"On":"Off");
	world_manager::GetWorldParam().double_sp = blOn;	
}

void SetNoSellPoint(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]禁止点卡交易开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"Off":"On");
	world_manager::GetWorldParam().forbid_cash_trade = blOn;	

}

void SetPVP(unsigned char blOn)
{
	GLog::log(GLOG_INFO,"GM:服务器%d[tag:%d]PVP开关为(%s)",
			world_manager::GetWorldIndex(),
			world_manager::GetWorldTag(),
			blOn?"On":"Off");
	world_manager::GetWorldParam().pve_mode = !blOn;	
}
}

