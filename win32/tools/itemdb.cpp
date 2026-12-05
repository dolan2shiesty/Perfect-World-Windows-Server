// itemdb.exe <elements.data>
// Lists the items of an elements.data as "id<TAB>pile_limit<TAB>name(UTF-8)",
// one per line, for pwserver's give command. Built with the gs's own reader
// (elementdataman) so the layout always matches the server.
#include "template/elementdataman.h"
#include <windows.h>
#include <stdio.h>

#define CASE_GET_ITEM_ARG(ESSENCE,ARG) case DT_##ESSENCE: { return ((ESSENCE*)dataptr)->ARG; } break;

static int pile_limit(elementdataman &dm, unsigned int id)
{
	DATA_TYPE datatype;
	const void * dataptr = dm.get_data_ptr(id, ID_SPACE_ESSENCE, datatype);
	if(dataptr == NULL || datatype == DT_INVALID)	return 0;

	// copied from itemdataman::get_item_pile_limit
	switch(datatype) {
	case DT_WEAPON_ESSENCE:
		return ((WEAPON_ESSENCE*)dataptr)->pile_num_max;

	case DT_ARMOR_ESSENCE:
		return ((ARMOR_ESSENCE*)dataptr)->pile_num_max;

	case DT_PROJECTILE_ESSENCE:
		return ((PROJECTILE_ESSENCE*)dataptr)->pile_num_max;

	case DT_DECORATION_ESSENCE:
		return ((DECORATION_ESSENCE*)dataptr)->pile_num_max;		

	case DT_STONE_ESSENCE:
		return ((STONE_ESSENCE*)dataptr)->pile_num_max;
		
	case DT_MEDICINE_ESSENCE:
		return ((MEDICINE_ESSENCE*)dataptr)->pile_num_max;

	case DT_WINGMANWING_ESSENCE:
		return ((WINGMANWING_ESSENCE*)dataptr)->pile_num_max;

	case DT_MATERIAL_ESSENCE:
		return ((MATERIAL_ESSENCE*)dataptr)->pile_num_max;

	case DT_DYE_TICKET_ESSENCE:
		return ((DYE_TICKET_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_DAMAGERUNE_ESSENCE:
		return ((DAMAGERUNE_ESSENCE*)dataptr)->pile_num_max;

	case DT_ARMORRUNE_ESSENCE:
		return ((ARMORRUNE_ESSENCE*)dataptr)->pile_num_max;

	case DT_SKILLTOME_ESSENCE:
		return ((SKILLTOME_ESSENCE*)dataptr)->pile_num_max;

	case DT_FLYSWORD_ESSENCE:
		return ((FLYSWORD_ESSENCE*)dataptr)->pile_num_max;

	case DT_TOWNSCROLL_ESSENCE:
		return ((TOWNSCROLL_ESSENCE*)dataptr)->pile_num_max;

	case DT_UNIONSCROLL_ESSENCE:
		return ((UNIONSCROLL_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_REVIVESCROLL_ESSENCE:
		return ((REVIVESCROLL_ESSENCE*)dataptr)->pile_num_max;

	case DT_ELEMENT_ESSENCE:
		return ((ELEMENT_ESSENCE*)dataptr)->pile_num_max;

	case DT_TASKMATTER_ESSENCE:
		return ((TASKMATTER_ESSENCE*)dataptr)->pile_num_max;

	case DT_TASKDICE_ESSENCE:
		return ((TASKDICE_ESSENCE*)dataptr)->pile_num_max;

	case DT_TOSSMATTER_ESSENCE:
		return ((TOSSMATTER_ESSENCE*)dataptr)->pile_num_max;

	case DT_TASKNORMALMATTER_ESSENCE:
		return ((TASKNORMALMATTER_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_FASHION_ESSENCE:
		return ((FASHION_ESSENCE*)dataptr)->pile_num_max;

	case DT_FACEPILL_ESSENCE:
		return ((FACEPILL_ESSENCE*)dataptr)->pile_num_max;

	case DT_FACETICKET_ESSENCE:
		return ((FACETICKET_ESSENCE*)dataptr)->pile_num_max;	
		
	case DT_GM_GENERATOR_ESSENCE:
		return ((FACETICKET_ESSENCE*)dataptr)->pile_num_max;
		
	case DT_PET_EGG_ESSENCE:
		return ((PET_EGG_ESSENCE*)dataptr)->pile_num_max;

	case DT_PET_FOOD_ESSENCE:
		return ((PET_FOOD_ESSENCE*)dataptr)->pile_num_max;
		
	case DT_FIREWORKS_ESSENCE:
		return ((FIREWORKS_ESSENCE*)dataptr)->pile_num_max;

	case DT_WAR_TANKCALLIN_ESSENCE:
		return ((WAR_TANKCALLIN_ESSENCE*)dataptr)->pile_num_max;

	case DT_SKILLMATTER_ESSENCE:
		return ((SKILLMATTER_ESSENCE*)dataptr)->pile_num_max;

	case DT_REFINE_TICKET_ESSENCE:
		return((REFINE_TICKET_ESSENCE*)dataptr)->pile_num_max;

	case DT_BIBLE_ESSENCE:
		return 1;	

	case DT_SPEAKER_ESSENCE:
		return 1;	

	case DT_AUTOMP_ESSENCE:
		return 1;	

	case DT_AUTOHP_ESSENCE:
		return 1;	

	case DT_DESTROYING_ESSENCE:
		return 1;

	case DT_DOUBLE_EXP_ESSENCE:
		return((DOUBLE_EXP_ESSENCE*)dataptr)->pile_num_max;		

	case DT_TRANSMITSCROLL_ESSENCE:
		return((TRANSMITSCROLL_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_GOBLIN_ESSENCE:		//lgc
		return ((GOBLIN_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_GOBLIN_EQUIP_ESSENCE:
		return ((GOBLIN_EQUIP_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_GOBLIN_EXPPILL_ESSENCE:
		return ((GOBLIN_EXPPILL_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_SELL_CERTIFICATE_ESSENCE:
		return ((SELL_CERTIFICATE_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_TARGET_ITEM_ESSENCE:
		return ((TARGET_ITEM_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_LOOK_INFO_ESSENCE:
		return ((LOOK_INFO_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_INC_SKILL_ABILITY_ESSENCE:
		return((INC_SKILL_ABILITY_ESSENCE*)dataptr)->pile_num_max;

	case DT_WEDDING_BOOKCARD_ESSENCE:
		return((WEDDING_BOOKCARD_ESSENCE*)dataptr)->pile_num_max;

	case DT_WEDDING_INVITECARD_ESSENCE:
		return((WEDDING_INVITECARD_ESSENCE*)dataptr)->pile_num_max;

	case DT_SHARPENER_ESSENCE:
		return((SHARPENER_ESSENCE*)dataptr)->pile_num_max;

	case DT_FACTION_MATERIAL_ESSENCE:
		return((FACTION_MATERIAL_ESSENCE*)dataptr)->pile_num_max;

	case DT_CONGREGATE_ESSENCE:
		return((CONGREGATE_ESSENCE*)dataptr)->pile_num_max;

	case DT_FORCE_TOKEN_ESSENCE:
		return((FORCE_TOKEN_ESSENCE*)dataptr)->pile_num_max;

	case DT_DYNSKILLEQUIP_ESSENCE:
		return((DYNSKILLEQUIP_ESSENCE*)dataptr)->pile_num_max;

	case DT_MONEY_CONVERTIBLE_ESSENCE:
		return((MONEY_CONVERTIBLE_ESSENCE*)dataptr)->pile_num_max;

	case DT_MONSTER_SPIRIT_ESSENCE:
		return ((MONSTER_SPIRIT_ESSENCE*)dataptr)->pile_num_max;

	case DT_POKER_ESSENCE:
		return((POKER_ESSENCE*)dataptr)->pile_num_max;

	case DT_POKER_DICE_ESSENCE:
		return((POKER_DICE_ESSENCE*)dataptr)->pile_num_max;
	
	case DT_SHOP_TOKEN_ESSENCE:
		return((SHOP_TOKEN_ESSENCE*)dataptr)->pile_num_max;

	case DT_UNIVERSAL_TOKEN_ESSENCE:
		return((UNIVERSAL_TOKEN_ESSENCE*)dataptr)->pile_num_max;
		
	case DT_FIREWORKS2_ESSENCE:
		return ((FIREWORKS2_ESSENCE*)dataptr)->pile_num_max;
		
	case DT_FIX_POSITION_TRANSMIT_ESSENCE:
		return ((FIX_POSITION_TRANSMIT_ESSENCE*)dataptr)->pile_num_max;


	CASE_GET_ITEM_ARG(ASTROLABE_ESSENCE, pile_num_max)
	CASE_GET_ITEM_ARG(ASTROLABE_RANDOM_ADDON_ESSENCE, pile_num_max)
	CASE_GET_ITEM_ARG(ASTROLABE_INC_INNER_POINT_VALUE_ESSENCE, pile_num_max)
	CASE_GET_ITEM_ARG(ASTROLABE_INC_EXP_ESSENCE, pile_num_max)
	CASE_GET_ITEM_ARG(ITEM_PACKAGE_BY_PROFESSION_ESSENCE, pile_num_max)

	default:
		return 0;
	}
	return 0;
}

static const namechar * item_name(elementdataman &dm, unsigned int id)
{
	DATA_TYPE datatype;
	const void * dataptr = dm.get_data_ptr(id, ID_SPACE_ESSENCE, datatype);
	if(dataptr == NULL || datatype == DT_INVALID)	return NULL;

	// same list, name field of each type
	switch(datatype) {
	case DT_WEAPON_ESSENCE:
		return ((WEAPON_ESSENCE*)dataptr)->name;

	case DT_ARMOR_ESSENCE:
		return ((ARMOR_ESSENCE*)dataptr)->name;

	case DT_PROJECTILE_ESSENCE:
		return ((PROJECTILE_ESSENCE*)dataptr)->name;

	case DT_DECORATION_ESSENCE:
		return ((DECORATION_ESSENCE*)dataptr)->name;		

	case DT_STONE_ESSENCE:
		return ((STONE_ESSENCE*)dataptr)->name;
		
	case DT_MEDICINE_ESSENCE:
		return ((MEDICINE_ESSENCE*)dataptr)->name;

	case DT_WINGMANWING_ESSENCE:
		return ((WINGMANWING_ESSENCE*)dataptr)->name;

	case DT_MATERIAL_ESSENCE:
		return ((MATERIAL_ESSENCE*)dataptr)->name;

	case DT_DYE_TICKET_ESSENCE:
		return ((DYE_TICKET_ESSENCE*)dataptr)->name;
	
	case DT_DAMAGERUNE_ESSENCE:
		return ((DAMAGERUNE_ESSENCE*)dataptr)->name;

	case DT_ARMORRUNE_ESSENCE:
		return ((ARMORRUNE_ESSENCE*)dataptr)->name;

	case DT_SKILLTOME_ESSENCE:
		return ((SKILLTOME_ESSENCE*)dataptr)->name;

	case DT_FLYSWORD_ESSENCE:
		return ((FLYSWORD_ESSENCE*)dataptr)->name;

	case DT_TOWNSCROLL_ESSENCE:
		return ((TOWNSCROLL_ESSENCE*)dataptr)->name;

	case DT_UNIONSCROLL_ESSENCE:
		return ((UNIONSCROLL_ESSENCE*)dataptr)->name;
	
	case DT_REVIVESCROLL_ESSENCE:
		return ((REVIVESCROLL_ESSENCE*)dataptr)->name;

	case DT_ELEMENT_ESSENCE:
		return ((ELEMENT_ESSENCE*)dataptr)->name;

	case DT_TASKMATTER_ESSENCE:
		return ((TASKMATTER_ESSENCE*)dataptr)->name;

	case DT_TASKDICE_ESSENCE:
		return ((TASKDICE_ESSENCE*)dataptr)->name;

	case DT_TOSSMATTER_ESSENCE:
		return ((TOSSMATTER_ESSENCE*)dataptr)->name;

	case DT_TASKNORMALMATTER_ESSENCE:
		return ((TASKNORMALMATTER_ESSENCE*)dataptr)->name;
	
	case DT_FASHION_ESSENCE:
		return ((FASHION_ESSENCE*)dataptr)->name;

	case DT_FACEPILL_ESSENCE:
		return ((FACEPILL_ESSENCE*)dataptr)->name;

	case DT_FACETICKET_ESSENCE:
		return ((FACETICKET_ESSENCE*)dataptr)->name;	
		
	case DT_GM_GENERATOR_ESSENCE:
		return ((FACETICKET_ESSENCE*)dataptr)->name;
		
	case DT_PET_EGG_ESSENCE:
		return ((PET_EGG_ESSENCE*)dataptr)->name;

	case DT_PET_FOOD_ESSENCE:
		return ((PET_FOOD_ESSENCE*)dataptr)->name;
		
	case DT_FIREWORKS_ESSENCE:
		return ((FIREWORKS_ESSENCE*)dataptr)->name;

	case DT_WAR_TANKCALLIN_ESSENCE:
		return ((WAR_TANKCALLIN_ESSENCE*)dataptr)->name;

	case DT_SKILLMATTER_ESSENCE:
		return ((SKILLMATTER_ESSENCE*)dataptr)->name;

	case DT_REFINE_TICKET_ESSENCE:
		return((REFINE_TICKET_ESSENCE*)dataptr)->name;

	case DT_BIBLE_ESSENCE:
		return ((BIBLE_ESSENCE*)dataptr)->name;	

	case DT_SPEAKER_ESSENCE:
		return ((SPEAKER_ESSENCE*)dataptr)->name;	

	case DT_AUTOMP_ESSENCE:
		return ((AUTOMP_ESSENCE*)dataptr)->name;	

	case DT_AUTOHP_ESSENCE:
		return ((AUTOHP_ESSENCE*)dataptr)->name;	

	case DT_DESTROYING_ESSENCE:
		return ((DESTROYING_ESSENCE*)dataptr)->name;

	case DT_DOUBLE_EXP_ESSENCE:
		return((DOUBLE_EXP_ESSENCE*)dataptr)->name;		

	case DT_TRANSMITSCROLL_ESSENCE:
		return((TRANSMITSCROLL_ESSENCE*)dataptr)->name;
	
	case DT_GOBLIN_ESSENCE:		//lgc
		return ((GOBLIN_ESSENCE*)dataptr)->name;
	
	case DT_GOBLIN_EQUIP_ESSENCE:
		return ((GOBLIN_EQUIP_ESSENCE*)dataptr)->name;
	
	case DT_GOBLIN_EXPPILL_ESSENCE:
		return ((GOBLIN_EXPPILL_ESSENCE*)dataptr)->name;
	
	case DT_SELL_CERTIFICATE_ESSENCE:
		return ((SELL_CERTIFICATE_ESSENCE*)dataptr)->name;
	
	case DT_TARGET_ITEM_ESSENCE:
		return ((TARGET_ITEM_ESSENCE*)dataptr)->name;
	
	case DT_LOOK_INFO_ESSENCE:
		return ((LOOK_INFO_ESSENCE*)dataptr)->name;
	
	case DT_INC_SKILL_ABILITY_ESSENCE:
		return((INC_SKILL_ABILITY_ESSENCE*)dataptr)->name;

	case DT_WEDDING_BOOKCARD_ESSENCE:
		return((WEDDING_BOOKCARD_ESSENCE*)dataptr)->name;

	case DT_WEDDING_INVITECARD_ESSENCE:
		return((WEDDING_INVITECARD_ESSENCE*)dataptr)->name;

	case DT_SHARPENER_ESSENCE:
		return((SHARPENER_ESSENCE*)dataptr)->name;

	case DT_FACTION_MATERIAL_ESSENCE:
		return((FACTION_MATERIAL_ESSENCE*)dataptr)->name;

	case DT_CONGREGATE_ESSENCE:
		return((CONGREGATE_ESSENCE*)dataptr)->name;

	case DT_FORCE_TOKEN_ESSENCE:
		return((FORCE_TOKEN_ESSENCE*)dataptr)->name;

	case DT_DYNSKILLEQUIP_ESSENCE:
		return((DYNSKILLEQUIP_ESSENCE*)dataptr)->name;

	case DT_MONEY_CONVERTIBLE_ESSENCE:
		return((MONEY_CONVERTIBLE_ESSENCE*)dataptr)->name;

	case DT_MONSTER_SPIRIT_ESSENCE:
		return ((MONSTER_SPIRIT_ESSENCE*)dataptr)->name;

	case DT_POKER_ESSENCE:
		return((POKER_ESSENCE*)dataptr)->name;

	case DT_POKER_DICE_ESSENCE:
		return((POKER_DICE_ESSENCE*)dataptr)->name;
	
	case DT_SHOP_TOKEN_ESSENCE:
		return((SHOP_TOKEN_ESSENCE*)dataptr)->name;

	case DT_UNIVERSAL_TOKEN_ESSENCE:
		return((UNIVERSAL_TOKEN_ESSENCE*)dataptr)->name;
		
	case DT_FIREWORKS2_ESSENCE:
		return ((FIREWORKS2_ESSENCE*)dataptr)->name;
		
	case DT_FIX_POSITION_TRANSMIT_ESSENCE:
		return ((FIX_POSITION_TRANSMIT_ESSENCE*)dataptr)->name;


	CASE_GET_ITEM_ARG(ASTROLABE_ESSENCE, name)
	CASE_GET_ITEM_ARG(ASTROLABE_RANDOM_ADDON_ESSENCE, name)
	CASE_GET_ITEM_ARG(ASTROLABE_INC_INNER_POINT_VALUE_ESSENCE, name)
	CASE_GET_ITEM_ARG(ASTROLABE_INC_EXP_ESSENCE, name)
	CASE_GET_ITEM_ARG(ITEM_PACKAGE_BY_PROFESSION_ESSENCE, name)

	default:
		return NULL;
	}
	return NULL;
}

int main(int argc, char **argv)
{
	if(argc < 2) { fprintf(stderr, "uso: itemdb <elements.data>\n"); return 2; }
	elementdataman dm;
	if(dm.load_data(argv[1]) != 0) { fprintf(stderr, "falha ao ler %s\n", argv[1]); return 1; }
	DATA_TYPE dt;
	for(unsigned int id = dm.get_first_data_id(ID_SPACE_ESSENCE, dt); id; id = dm.get_next_data_id(ID_SPACE_ESSENCE, dt))
	{
		int pile = pile_limit(dm, id);
		if(pile <= 0) continue;   // not an item
		const namechar *name = item_name(dm, id);
		int n = 0;
		while(name && n < 32 && name[n]) ++n;
		char utf8[256] = "";
		WideCharToMultiByte(CP_UTF8, 0, (const wchar_t *)name, n, utf8, sizeof(utf8) - 1, NULL, NULL);
		for(char *p = utf8; *p; ++p) if(*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
		printf("%u\t%d\t%s\n", id, pile, utf8);
	}
	return 0;
}
