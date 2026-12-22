/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (c) ZeniMax Media Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * Item spawning.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "savegame/tables/spawnfunc_decs.h"
#include "header/g_skeletons.h"

#define LEG_WAIT_TIME 1
#define MAX_LEGSFRAME 23

#define SPAWNGROW_LIFESPAN 0.3

typedef struct
{
	const char *name;
	void (*spawn)(edict_t *ent);
} spawn_t;

static spawn_t spawns[] = {
#include "savegame/tables/spawnfunc_list.h"
};

/* Definition of dynamic object */
typedef struct
{
	char classname[MAX_QPATH];
	/* could be up to three models */
	char model_path[MAX_QPATH * 3];
	vec3_t scale;
	char entity_type[MAX_QPATH];
	vec3_t mins;
	vec3_t maxs;
	char noshadow[MAX_QPATH];
	int solidflag;
	float walk_speed;
	float run_speed;
	int speed;
	int lighting;
	int blending;
	char target_sequence[MAX_QPATH];
	int misc_value;
	int no_mip;
	char spawn_sequence[MAX_QPATH];
	char description[MAX_QPATH];
	/* Additional fields */
	vec3_t color;
	int health;
	int mass;
	int damage;
	int damage_range;
	vec3_t damage_aim;
	gibtype_t gib;
	int gib_health;
} dynamicentity_t;

static dynamicentity_t *dynamicentities;
static int ndynamicentities;
static int nstaticentities;

static void
DynamicSpawnSetScale(edict_t *self)
{
	/* copy to other parts if zero */
	if (!st.scale[1])
	{
		st.scale[1] = st.scale[0];
	}

	if (!st.scale[2])
	{
		st.scale[2] = st.scale[0];
	}

	/* Copy to entity scale field */
	VectorCopy(st.scale, self->rrs.scale);
}

/*
 * Spawn method does not require any models to attach, so remove posible model
 * attached by dynamic spawn. In most cases spawn function will replace model
 * to correct one if need.
 */
void
DynamicResetSpawnModels(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.modelindex = 0;
	self->s.modelindex2 = 0;
	self->s.modelindex3 = 0;
}

void
DynamicSpawnRemoveUnexistedModels(edict_t *self)
{
	int num;

	if (self->s.modelindex &&
		(!gi.GetModelInfo(self->s.modelindex, &num, NULL, NULL) ||
		 !num))
	{
		self->s.modelindex = 0;
	}

	if (self->s.modelindex2 &&
		(!gi.GetModelInfo(self->s.modelindex2, &num, NULL, NULL) ||
		 !num))
	{
		self->s.modelindex2 = 0;
	}

	if (self->s.modelindex3 &&
		(!gi.GetModelInfo(self->s.modelindex3, &num, NULL, NULL) ||
		 !num))
	{
		self->s.modelindex3 = 0;
	}
}

static gibtype_t
DynamicSpawnGibFromName(const char *gib_type)
{
	if (!gib_type || !gib_type[0])
	{
		return GIB_NONE;
	}

	if (strlen(gib_type) <= 2 && gib_type[0] >= '0' && gib_type[0] <= '9')
	{
		/* Heretic 2: type is started from number */
		int gib_val;

		gib_val = (int)strtol(gib_type, (char **)NULL, 10);
		switch (gib_val)
		{
			case 0: return GIB_STONE;
			case 1: return GIB_GREYSTONE;
			case 2: return GIB_CLOTH;
			case 3: return GIB_METALLIC;
			case 4: return GIB_ORGANIC;
			case 5: return GIB_POTTERY;
			case 6: return GIB_GLASS;
			case 7: return GIB_LEAF;
			case 8: return GIB_WOOD;
			case 9: return GIB_BROWNSTONE;
			case 10: return GIB_NONE;
			case 11: return GIB_INSECT;
			default: return GIB_NONE;
		}
	}

	/* Combined ReMaster names and Heretic 2 materials */
	if (!strcmp(gib_type, "none"))
	{
		return GIB_NONE;
	}
	else if (!strcmp(gib_type, "metal") ||
		!strcmp(gib_type, "metallic"))
	{
		return GIB_METALLIC;
	}
	else if (!strcmp(gib_type, "flesh") ||
		!strcmp(gib_type, "organic"))
	{
		return GIB_ORGANIC;
	}
	else if (!strcmp(gib_type, "stone"))
	{
		return GIB_STONE;
	}
	else if (!strcmp(gib_type, "greystone"))
	{
		return GIB_GREYSTONE;
	}
	else if (!strcmp(gib_type, "cloth"))
	{
		return GIB_CLOTH;
	}
	else if (!strcmp(gib_type, "pottery"))
	{
		return GIB_POTTERY;
	}
	else if (!strcmp(gib_type, "glass"))
	{
		return GIB_GLASS;
	}
	else if (!strcmp(gib_type, "leaf"))
	{
		return GIB_LEAF;
	}
	else if (!strcmp(gib_type, "wood"))
	{
		return GIB_WOOD;
	}
	else if (!strcmp(gib_type, "brownstone"))
	{
		return GIB_BROWNSTONE;
	}
	else if (!strcmp(gib_type, "insect"))
	{
		return GIB_INSECT;
	}

	return GIB_NONE;
}

static void
DynamicSpawnUpdate(edict_t *self, dynamicentity_t *data)
{
	/* update properties by dynamic properties */
	char model_path[MAX_QPATH * 3];
	char *semicolon, *curr;

	Q_strlcpy(model_path, data->model_path,
		Q_min(sizeof(model_path), sizeof(data->model_path)));

	/* first model */
	curr = model_path;
	semicolon = strchr(curr, ';');
	if (semicolon)
	{
		*semicolon = 0;
		semicolon ++;
	}

	self->s.modelindex = gi.modelindex(curr);

	/* second model */
	if (semicolon)
	{
		curr = semicolon;
		semicolon = strchr(curr, ';');
		if (semicolon)
		{
			*semicolon = 0;
			semicolon ++;
		}
		self->s.modelindex2 = gi.modelindex(curr);
	}

	/* third model */
	if (semicolon)
	{
		curr = semicolon;
		semicolon = strchr(curr, ';');
		if (semicolon)
		{
			*semicolon = 0;
			semicolon ++;
		}
		self->s.modelindex3 = gi.modelindex(curr);
	}

	if (semicolon)
	{
		gi.dprintf("%s: '%s' use more than three models: %s\n",
			__func__, self->classname, semicolon);
	}

	VectorCopy(data->mins, self->mins);
	VectorCopy(data->maxs, self->maxs);
	VectorCopy(data->damage_aim, self->damage_aim);
	self->gib = data->gib;
	/* Heretic 2 material types */
	if (self->gibtype && self->gibtype[0])
	{
		self->gib = DynamicSpawnGibFromName(self->gibtype);
	}

	/* has updated scale */
	if (st.scale[0] || st.scale[1] || st.scale[2])
	{
		DynamicSpawnSetScale(self);
	}
	else
	{
		VectorCopy(data->scale, self->rrs.scale);
	}

	self->rrs.alpha = 1.0;

	self->monsterinfo.scale = (
		self->rrs.scale[0] +
		self->rrs.scale[1] +
		self->rrs.scale[2]
	) / 3;

	self->monsterinfo.run_dist = data->run_speed;
	self->monsterinfo.walk_dist = data->walk_speed;

	/* override only by non zero value and only zero value*/
	if (data->health && !self->health)
	{
		self->health = data->health;
	}

	if (data->mass && !self->mass)
	{
		self->mass = data->mass;
	}

	if (data->damage && !self->dmg)
	{
		self->dmg = data->damage;
	}

	if (data->damage_range && !self->dmg_range)
	{
		self->dmg_range = data->damage_range;
	}

	/* set default solid flag */
	if (data->solidflag)
	{
		self->solid = SOLID_BBOX;
	}
	else
	{
		self->solid = SOLID_NOT;
	}
}

void
dynamicspawn_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (!self->message || !self->message[0])
	{
		gi.centerprintf(other, "Entity classname: %s", self->classname);
		return;
	}

	gi.centerprintf(other, "Entity description: %s", self->message);
}

void
dynamicspawn_think(edict_t *self)
{
	M_SetAnimGroupFrame(self, "idle", true);
	self->nextthink = level.time + FRAMETIME;
}

static void
DynamicSpawn(edict_t *self, dynamicentity_t *data)
{
	const dmdxframegroup_t * frames;
	int num;

	/* All other properties could be updated in DynamicSpawnUpdate */
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;

	/* set message only if it has description */
	if (data->description[0])
	{
		self->message = data->description;
	}

	/* Set Mins/Maxs based on first frame */
	gi.GetModelFrameInfo(self->s.modelindex, self->s.frame,
		self->mins, self->maxs);

	gi.linkentity(self);

	/* Set Mins/Maxs based on whole model frames in animation group */
	frames = gi.GetModelInfo(self->s.modelindex, &num, NULL, NULL);
	if (frames && num)
	{
		qboolean has_idle = false;
		float speed;
		size_t i;

		monster_dynamic_setinfo(self);

		speed = (self->maxs[0] - self->mins[0]);

		if (self->monsterinfo.run_dist <= 0)
		{
			self->monsterinfo.run_dist = speed;
		}

		if (self->monsterinfo.walk_dist <= 0)
		{
			self->monsterinfo.walk_dist = speed / 2;
		}

		if (self->health <= 0)
		{
			self->health = 100;
		}

		if (self->mass <= 0)
		{
			self->mass = 100;
		}

		for (i = 0; i < num; i++)
		{
			if (!strcmp(frames[i].name, "walk") ||
				!strcmp(frames[i].name, "run"))
			{
				self->movetype = MOVETYPE_STEP;
				walkmonster_start(self);
				break;
			}
			else if (!strcmp(frames[i].name, "swim"))
			{
				self->movetype = MOVETYPE_STEP;
				swimmonster_start(self);
				break;
			}
			else if (!strcmp(frames[i].name, "fly"))
			{
				self->movetype = MOVETYPE_STEP;
				flymonster_start(self);
				break;
			}
			else if (!strcmp(frames[i].name, "idle"))
			{
				has_idle = true;
			}
		}

		if (has_idle && self->movetype != MOVETYPE_STEP)
		{
			self->think = dynamicspawn_think;
			self->nextthink = level.time + FRAMETIME;
		}
	}

	if (self->movetype != MOVETYPE_STEP)
	{
		self->touch = dynamicspawn_touch;
	}
}

static int
DynamicSpawnSearch(const char *name)
{
	int start, end;

	start = 0;
	end = ndynamicentities - 1;

	while (start <= end)
	{
		int i, res;

		i = start + (end - start) / 2;

		res = Q_stricmp(dynamicentities[i].classname, name);
		if (res == 0)
		{
			return i;
		}
		else if (res < 0)
		{
			start = i + 1;
		}
		else
		{
			end = i - 1;
		}
	}

	return -1;
}

static qboolean
Spawn_CheckCoop_MapHacks(edict_t *ent)
{
	if (!coop->value || !ent)
	{
		return false;
	}

	if (!Q_stricmp(level.mapname, "xsewer1"))
	{
		if (ent->classname && !Q_stricmp(ent->classname, "trigger_relay") &&
			ent->target && !Q_stricmp(ent->target, "t3") &&
			ent->targetname && !Q_stricmp(ent->targetname, "t2"))
		{
			return true;
		}

		if (ent->classname && !Q_stricmp(ent->classname, "func_button") &&
			ent->target && !Q_stricmp(ent->target, "t16") &&
			ent->model && !Q_stricmp(ent->model, "*71"))
		{
			ent->message = "Overflow valve maintenance\nhatch A opened.";
			return false;
		}

		if (ent->classname && !Q_stricmp(ent->classname, "trigger_once") &&
			ent->model && !Q_stricmp(ent->model, "*3"))
		{
			ent->message = "Overflow valve maintenance\nhatch B opened.";
			return false;
		}
	}

	return false;
}

typedef struct {
	const char *name;
	int cid;
} names2cid_t;

static names2cid_t names2cid[] = {
	{"func_button", CID_BUTTON},
	{"func_door", CID_FUNC_DOOR},
	{"func_door_rotating", CID_FUNC_ROTATE},
	{"func_rotating", CID_FUNC_ROTATE},
	{"trigger_Activate", CID_TRIGGER},
	{"trigger_always", CID_TRIGGER},
	{"trigger_Damage", CID_TRIG_DAMAGE},
	{"trigger_Deactivate", CID_TRIGGER},
	{"trigger_counter", CID_TRIGGER},
	{"trigger_elevator", CID_TRIGGER},
	{"trigger_fogdensity", CID_TRIGGER},
	{"trigger_lightning", CID_TRIGGER},
	{"trigger_mappercentage", CID_TRIGGER},
	{"trigger_quit_to_menu", CID_TRIGGER},
	{"trigger_mission_give", CID_TRIGGER},
	{"trigger_mission_take", CID_TRIGGER},
	{"trigger_multiple", CID_TRIGGER},
	{"trigger_playerpushbutton", CID_TRIGGER},
	{"trigger_playerpushlever", CID_TRIGGER},
	{"trigger_playerusepuzzle", CID_TRIGGER},
	{"trigger_push", CID_TRIG_PUSH},
	{"trigger_puzzle", CID_TRIGGER},
	{"trigger_once", CID_TRIGGER},
	{"trigger_quake", CID_TRIGGER},
	{"trigger_relay", CID_TRIGGER},
	{"trigger_farclip", CID_TRIGGER},
	{"trigger_endgame", CID_TRIGGER},
	{"misc_teleporter", CID_TELEPORTER},
	{"misc_update_spawner", CID_TRIGGER},
	{"monster_gorgon", CID_GORGON},
	{"monster_rat", CID_RAT},
	{"monster_plagueElf", CID_PLAGUEELF},
	{"monster_fish", CID_FISH},
	{"monster_harpy", CID_HARPY},
	{"monster_spreader", CID_SPREADER},
	{"monster_assassin", CID_ASSASSIN},
	{"monster_chicken", CID_CHICKEN},
	{"monster_tcheckrik_male", CID_TCHECKRIK},
	{"monster_gkrokon", CID_GKROKON},
	{"monster_rat_giant", CID_RAT},
	{"monster_palace_plague_guard", CID_PLAGUEELF},
	{"monster_palace_plague_guard_invisible", CID_PLAGUEELF},
	{"monster_elflord", CID_ELFLORD},
	{"monster_ssithra", CID_SSITHRA},
	{"monster_mssithra", CID_MSSITHRA},
	{"monster_chkroktk", CID_RAT},
	{"monster_tcheckrik_female", CID_TCHECKRIK},
	{"monster_tcheckrik_mothers", CID_MOTHER},
	{"monster_high_priestess", CID_HIGHPRIESTESS},
	{"monster_ogle", CID_OGLE},
	{"monster_seraph_overlord", CID_SERAPH_OVERLORD},
	{"monster_seraph_guard", CID_SERAPH_GUARD},
	{"monster_bee", CID_BEE},
	{"monster_morcalavin", CID_MORK},
	{"monster_trial_beast", CID_TBEAST},
	{"character_corvus1", CID_CORVUS},
	{"character_corvus2", CID_CORVUS2},
	{"character_corvus3", CID_CORVUS3},
	{"character_corvus4", CID_CORVUS4},
	{"character_corvus5", CID_CORVUS5},
	{"character_corvus6", CID_CORVUS6},
	{"character_corvus7", CID_CORVUS7},
	{"character_corvus8", CID_CORVUS8},
	{"character_corvus9", CID_CORVUS9},
	{"character_dranor", CID_DRANOR},
	{"character_elflord", CID_C_ELFLORD},
	{"character_highpriestess", CID_C_HIGHPRIESTESS},
	{"character_highpriestess2", CID_C_HIGHPRIESTESS2},
	{"character_morcalavin", CID_C_MORCALAVIN},
	{"character_sidhe_guard", CID_PLAGUEELF},
	{"character_siernan1", CID_C_SIERNAN1},
	{"character_siernan2", CID_C_SIERNAN2},
	{"character_ssithra_scout", CID_SSITHRA_SCOUT},
	{"character_ssithra_victim", CID_SSITHRA_VICTIM},
	{"character_tome", CID_C_TOME},
	{"breakable_brush", CID_BBRUSH},
	{"light_walltorch", CID_LIGHT},
	{"light_floortorch", CID_LIGHT},
	{"light_torch1", CID_LIGHT},
	{"light_gem2", CID_LIGHT},
	{"light_chandelier1", CID_LIGHT},
	{"light_chandelier2", CID_LIGHT},
	{"light_chandelier3", CID_LIGHT},
	{"light_lantern1", CID_LIGHT},
	{"light_lantern2", CID_LIGHT},
	{"light_lantern3", CID_LIGHT},
	{"light_lantern4", CID_LIGHT},
	{"light_lantern5", CID_LIGHT},
	{"light_buglight", CID_LIGHT},
	{"env_fire", CID_OBJECT},
	{"env_dust", CID_OBJECT},
	{"env_smoke", CID_OBJECT},
	{"env_mist", CID_OBJECT},
	{"env_bubbler", CID_OBJECT},
	{"env_water_drip", CID_OBJECT},
	{"env_water_fountain", CID_OBJECT},
	{"env_waterfall_base", CID_OBJECT},
	{"env_sun1", CID_OBJECT},
	{"env_muck", CID_OBJECT},
	{"obj_andwallhanging", CID_OBJECT},
	{"obj_banner", CID_OBJECT},
	{"obj_banneronpole", CID_OBJECT},
	{"obj_barrel", CID_OBJECT},
	{"obj_barrel_explosive", CID_OBJECT},
	{"obj_barrel_metal", CID_OBJECT},
	{"obj_basket", CID_OBJECT},
	{"obj_bench", CID_OBJECT},
	{"obj_bigcrystal", CID_OBJECT},
	{"obj_biotank", CID_OBJECT},
	{"obj_bloodsplat", CID_OBJECT},
	{"obj_bookclosed", CID_OBJECT},
	{"obj_bookopen", CID_OBJECT},
	{"obj_bottle1", CID_OBJECT},
	{"obj_broom", CID_OBJECT},
	{"obj_bucket", CID_OBJECT},
	{"obj_bush1", CID_OBJECT},
	{"obj_bush2", CID_OBJECT},
	{"obj_cactus", CID_OBJECT},
	{"obj_cactus3", CID_OBJECT},
	{"obj_cactus4", CID_OBJECT},
	{"obj_cauldron", CID_OBJECT},
	{"obj_chair1", CID_OBJECT},
	{"obj_chair2", CID_OBJECT},
	{"obj_chair3", CID_OBJECT},
	{"obj_chest1", CID_OBJECT},
	{"obj_chest2", CID_OBJECT},
	{"obj_chest3", CID_OBJECT},
	{"obj_choppeddude", CID_OBJECT},
	{"obj_claybowl", CID_OBJECT},
	{"obj_clayjar", CID_OBJECT},
	{"obj_cocoon", CID_OBJECT},
	{"obj_cocoonopen", CID_OBJECT},
	{"obj_cog1", CID_OBJECT},
	{"obj_corpse1", CID_OBJECT},
	{"obj_corpse2", CID_OBJECT},
	{"obj_corpse_ogle", CID_OBJECT},
	{"obj_corpse_ssithra", CID_OBJECT},
	{"obj_dying_elf", CID_OBJECT},
	{"obj_eggpan", CID_OBJECT},
	{"obj_eyeball_jar", CID_OBJECT},
	{"obj_firepot", CID_OBJECT},
	{"obj_fishhead1", CID_OBJECT},
	{"obj_fishhead2", CID_OBJECT},
	{"obj_fishtrap", CID_OBJECT},
	{"obj_flagonpole", CID_OBJECT},
	{"obj_floor_candelabrum", CID_OBJECT},
	{"obj_fountain_fish", CID_OBJECT},
	{"obj_frypan", CID_OBJECT},
	{"obj_gascan", CID_OBJECT},
	{"obj_gorgonbones", CID_OBJECT},
	{"obj_grass", CID_OBJECT},
	{"obj_hangingdude", CID_OBJECT},
	{"obj_hanging_ogle", CID_OBJECT},
	{"obj_hivepriestessssymbol", CID_OBJECT},
	{"obj_jawbone", CID_OBJECT},
	{"obj_jug1", CID_OBJECT},
	{"obj_kettle", CID_OBJECT},
	{"obj_lab_parts_container", CID_OBJECT},
	{"obj_lab_tray", CID_OBJECT},
	{"obj_larva", CID_OBJECT},
	{"obj_larvabrokenegg", CID_OBJECT},
	{"obj_larvaegg", CID_OBJECT},
	{"obj_lever1", CID_LEVER},
	{"obj_lever2", CID_LEVER},
	{"obj_lever3", CID_LEVER},
	{"obj_metalchunk1", CID_OBJECT},
	{"obj_metalchunk2", CID_OBJECT},
	{"obj_metalchunk3", CID_OBJECT},
	{"obj_minecart", CID_OBJECT},
	{"obj_minecart2", CID_OBJECT},
	{"obj_minecart3", CID_OBJECT},
	{"obj_moss1", CID_OBJECT},
	{"obj_moss2", CID_OBJECT},
	{"obj_moss3", CID_OBJECT},
	{"obj_moss4", CID_OBJECT},
	{"obj_moss5", CID_OBJECT},
	{"obj_nest", CID_OBJECT},
	{"obj_pick", CID_OBJECT},
	{"obj_pipe1", CID_OBJECT},
	{"obj_pipe2", CID_OBJECT},
	{"obj_pipewheel", CID_OBJECT},
	{"obj_plant1", CID_OBJECT},
	{"obj_plant2", CID_OBJECT},
	{"obj_plant3", CID_OBJECT},
	{"obj_pot1", CID_OBJECT},
	{"obj_pot2", CID_OBJECT},
	{"obj_pottedplant", CID_OBJECT},
	{"obj_pushcart", CID_OBJECT},
	{"obj_queenthrone", CID_OBJECT},
	{"obj_queenchair", CID_OBJECT},
	{"obj_ring_plaque2", CID_OBJECT},
	{"obj_rocks1", CID_OBJECT},
	{"obj_rocks2", CID_OBJECT},
	{"obj_rope", CID_OBJECT},
	{"obj_ropechain", CID_OBJECT},
	{"obj_scroll", CID_OBJECT},
	{"obj_seasonglobe", CID_OBJECT},
	{"obj_shovel", CID_OBJECT},
	{"obj_shrine", CID_OBJECT},
	{"obj_sign1", CID_OBJECT},
	{"obj_sign4", CID_OBJECT},
	{"obj_skullpole", CID_OBJECT},
	{"obj_spellbook", CID_OBJECT},
	{"obj_stalactite1", CID_OBJECT},
	{"obj_stalactite2", CID_OBJECT},
	{"obj_stalactite3", CID_OBJECT},
	{"obj_statue_boulderfish", CID_OBJECT},
	{"obj_statue_corvus", CID_OBJECT},
	{"obj_statue_dolphin1", CID_OBJECT},
	{"obj_statue_dolphin2", CID_OBJECT},
	{"obj_statue_dolphin3", CID_OBJECT},
	{"obj_statue_dolphin4", CID_OBJECT},
	{"obj_statue_dragon", CID_OBJECT},
	{"obj_statue_dragonhead", CID_OBJECT},
	{"obj_statue_duckbill1", CID_OBJECT},
	{"obj_statue_duckbill2", CID_OBJECT},
	{"obj_statue_guardian", CID_OBJECT},
	{"obj_statue_saraphbust", CID_OBJECT},
	{"obj_statue_sariph", CID_OBJECT},
	{"obj_statue_sithraguard", CID_OBJECT},
	{"obj_statue_tchecktrik_bust", CID_OBJECT},
	{"obj_statue_techeckrikleft", CID_OBJECT},
	{"obj_statue_techeckrikright", CID_OBJECT},
	{"obj_statue_techeckriktomb", CID_OBJECT},
	{"obj_stein", CID_OBJECT},
	{"obj_swampflat_top", CID_OBJECT},
	{"obj_swampflat_bottom", CID_OBJECT},
	{"obj_table1", CID_OBJECT},
	{"obj_table2", CID_OBJECT},
	{"obj_tapper", CID_OBJECT},
	{"obj_throne", CID_OBJECT},
	{"obj_torture_bed", CID_OBJECT},
	{"obj_torture_ironmaiden", CID_OBJECT},
	{"obj_torture_rack", CID_OBJECT},
	{"obj_torture_table", CID_OBJECT},
	{"obj_torture_wallring", CID_OBJECT},
	{"obj_tree", CID_OBJECT},
	{"obj_tree2", CID_OBJECT},
	{"obj_tree3", CID_OBJECT},
	{"obj_treefallen", CID_OBJECT},
	{"obj_treestump", CID_OBJECT},
	{"obj_treetall", CID_OBJECT},
	{"obj_treetop", CID_OBJECT},
	{"obj_urn", CID_OBJECT},
	{"obj_venusflytrap", CID_OBJECT},
	{"obj_wallringplaque", CID_OBJECT},
	{"obj_web", CID_OBJECT},
	{"obj_wheelbarrow", CID_OBJECT},
	{"obj_wheelbarrowdamaged", CID_OBJECT},
	{"obj_woodpile", CID_OBJECT},
	{"obj_morcalavin_barrier", CID_OBJECT},
	{"flamethrower", CID_FLAMETHROWER},
	{"shrine_heal", CID_TRIGGER},
	{"shrine_armor", CID_TRIGGER},
	{"shrine_staff", CID_TRIGGER},
	{"shrine_lung", CID_TRIGGER},
	{"shrine_armor_gold", CID_TRIGGER},
	{"shrine_light", CID_TRIGGER},
	{"shrine_mana", CID_TRIGGER},
	{"shrine_ghost", CID_TRIGGER},
	{"shrine_reflect", CID_TRIGGER},
	{"shrine_powerup", CID_TRIGGER},
	{"shrine_speed", CID_TRIGGER},
	{"shrine_random", CID_TRIGGER},
	{"script_runner", CID_TRIGGER},
};

#define NUM_CID_NAMES (sizeof(names2cid) / sizeof(names2cid[0]))

static int
GetCIDForName(const char *name)
{
	size_t i;

	if (!name || !*name)
	{
		return -1;
	}

	for (i = 0; i < NUM_CID_NAMES; i++)
	{
		if (!strcmp(names2cid[i].name, name))
		{
			return names2cid[i].cid;
		}
	}

	return -1;
}

static const spawn_t *
StaticSpawnSearch(const char *classname)
{
	int start, end;

	start = 0;
	end = nstaticentities - 1;

	while (start <= end)
	{
		int i, res;

		i = start + (end - start) / 2;

		res = Q_stricmp(spawns[i].name, classname);
		if (res == 0)
		{
			return &spawns[i];
		}
		else if (res < 0)
		{
			start = i + 1;
		}
		else
		{
			end = i - 1;
		}
	}

	return NULL;
}

/*
 * Finds the spawn function for
 * the entity and calls it
 */
void
ED_CallSpawn(edict_t *ent)
{
	const spawn_t *s;
	gitem_t *item;
	int i, dyn_id;

	if (!ent)
	{
		return;
	}

	if (!ent->classname)
	{
		gi.dprintf("%s: NULL classname\n", __func__);
		G_FreeEdict(ent);
		return;
	}

	ent->gravityVector[0] = 0.0;
	ent->gravityVector[1] = 0.0;
	ent->gravityVector[2] = -1.0;

	if (st.health_multiplier <= 0)
	{
		st.health_multiplier = 1.0;
	}

	if (!strcmp(ent->classname, "weapon_nailgun"))
	{
		ent->classname = (FindItem("ETF Rifle"))->classname;
	}

	if (!strcmp(ent->classname, "ammo_nails"))
	{
		ent->classname = (FindItem("Flechettes"))->classname;
	}

	if (!strcmp(ent->classname, "weapon_heatbeam"))
	{
		ent->classname = (FindItem("Plasma Beam"))->classname;
	}

	/* Infinity mod fix */
	if (!strcmp(ent->classname, "item_pistol"))
	{
		ent->classname = "weapon_pistol";
	}

	/* search dynamic definitions */
	dyn_id = -1;
	if (dynamicentities && ndynamicentities)
	{
		dyn_id = DynamicSpawnSearch(ent->classname);

		if (dyn_id >= 0)
		{
			DynamicSpawnUpdate(ent, &dynamicentities[dyn_id]);
		}
	}

	/* No dynamic description */
	if (dyn_id < 0)
	{
		if (st.scale[0] || st.scale[1] || st.scale[2])
		{
			DynamicSpawnSetScale(ent);
		}
		else
		{
			VectorSet(ent->rrs.scale, 1.0, 1.0, 1.0);
		}
	}

	/* check item spawn functions */
	for (i = 0, item = itemlist; i < itemlist_len; i++, item++)
	{
		if (!item->classname)
		{
			continue;
		}

		if (!strcmp(item->classname, ent->classname))
		{
			/* found it */
			SpawnItem(ent, item);
			return;
		}
	}

	/* check normal spawn functions */
	s = StaticSpawnSearch(ent->classname);
	if (s)
	{
		int s_sid;

		s_sid = GetCIDForName(ent->classname);

		// found it
		if ((s_sid != -1) && !Cid_init[s_sid])		// Need to call once per level that item is on
		{
			classStaticsInits[s_sid]();
			Cid_init[s_sid] = -1;
			ent->classID = s_sid;						// Make sure classID is set
		}

		ent->classID = 0;
		if (s_sid != -1)
		{
			ent->classID = s_sid;
		}

		/* found it */
		s->spawn(ent);
		return;
	}

	if (dyn_id >= 0 && dynamicentities[dyn_id].model_path[0])
	{
		/* spawn only if know model */
		DynamicSpawn(ent, &dynamicentities[dyn_id]);

		return;
	}

	/* SiN entity could have model path as model field */
	if (ent->model && (ent->model[0] != '*') && (strlen(ent->model) > 4))
	{
		const char *ext;

		ext = COM_FileExtension(ent->model);
		if (!strcmp(ext, "def"))
		{
			dynamicentity_t self = {0};

			Q_strlcpy(self.classname, ent->classname, sizeof(self.classname));
			snprintf(self.model_path, sizeof(self.model_path), "models/%s", ent->model);

			if (gi.LoadFile(self.model_path, NULL) > 4)
			{
				/* Set default size */
				VectorSet(self.mins, -16, -16, -16);
				VectorSet(self.maxs, 16, 16, 16);

				DynamicSpawnUpdate(ent, &self);
				DynamicSpawn(ent, &self);
				return;
			}
		}
	}

	gi.dprintf("%s doesn't have a spawn function\n", ent->classname);
}

char *
ED_NewString(const char *string, qboolean raw, unsigned short tag)
{
	char *newb;
	size_t l;

	if (!string)
	{
		return NULL;
	}

	l = strlen(string) + 1;

	newb = gi.TagMalloc(l, tag);

	if (!raw)
	{
		char *new_p;
		int i;

		new_p = newb;

		for (i = 0; i < l; i++)
		{
			if ((i < l - 1) && (string[i] == '\\'))
			{
				i++;

				if (string[i] == 'n')
				{
					*new_p++ = '\n';
				}
				else
				{
					*new_p++ = '\\';
				}
			}
			else
			{
				*new_p++ = string[i];
			}
		}
	}
	else
	{
		/* just copy without convert */
		memcpy(newb, string, l);
	}

	return newb;
}

static unsigned
ED_ParseColorField(const char *value)
{
	/* space means rgba as values */
	if (strchr(value, ' '))
	{
		float v[4] = { 0, 0, 0, 1.0f };
		qboolean is_float = true;
		char *color_buffer, *tmp;
		int i;

		color_buffer = strdup(value);
		tmp = color_buffer;

		for (i = 0; i < 4; i++)
		{
			v[i] = (float)strtod(COM_Parse(&tmp), (char **)NULL);

			if (v[i] > 1.0f)
			{
				is_float = false;
			}

			if (!tmp)
			{
				break;
			}
		}
		free(color_buffer);

		/* convert to bytes */
		if (is_float)
		{
			for (i = 0; i < 4; i++)
			{
				v[i] *= 255.f;
			}
		}

		return ((byte)v[3]) |
				(((byte)v[2]) << 8) |
				(((byte)v[1]) << 16) |
				(((byte)v[0]) << 24);
	}

	/* integral */
	return atoi(value);
}

static void
ED_ParseScaleField(vec_t *vec, const char *value, const char* name, const edict_t *ent)
{
	int count;

	count = sscanf(value, "%f %f %f", &vec[0], &vec[1], &vec[2]);
	if (count == 1)
	{
		vec[2] = vec[1] = vec[0];
	}
	else if(count != 3)
	{
		memset(vec, 0, sizeof(vec3_t));
		gi.dprintf("%s: entity %d: incomplete '%s' field value '%s'\n",
			__func__, ent->s.number, name, value);
	}
}

/*
 * Takes a key/value pair and sets
 * the binary values in an edict
 */
static void
ED_ParseField(const char *key, const char *value, edict_t *ent)
{
	const field_t *f;
	void *b;
	vec_t *vec;

	if (!ent || !value || !key)
	{
		return;
	}

	f = FindSpawntempField(key);
	if (f)
	{
		b = (byte *)&st + f->ofs;
	}
	else
	{
		f = FindSpawnfield(key);
		if (!f)
		{
			gi.dprintf("'%s' is not a field. Value is '%s'\n", key, value);
			return;
		}

		b = (byte *)ent + f->ofs;
	}

	switch (f->type)
	{
		case F_GRAWSTRING:
			*(char **)b = ED_NewString(value, true, TAG_GAME);
			break;
		case F_LRAWSTRING:
			*(char **)b = ED_NewString(value, true, TAG_LEVEL);
			break;
		case F_LSTRING:
			*(char **)b = ED_NewString(value, false, TAG_LEVEL);
			break;
		case F_VECTOR:
			vec = b;
			if (sscanf(value, "%f %f %f", &vec[0], &vec[1], &vec[2]) != 3)
			{
				memset(vec, 0, sizeof(vec3_t));
				gi.dprintf("%s: entity %d: incomplete '%s' field value '%s'\n",
					__func__, ent->s.number, f->name, value);
			}
			break;
		case F_INT:
			*(int *)b = (int)strtol(value, (char **)NULL, 10);
			break;
		case F_FLOAT:
			*(float *)b = (float)strtod(value, (char **)NULL);
			break;
		case F_ANGLEHACK:
			vec = b;
			vec[0] = 0;
			vec[1] = (vec_t)strtod(value, (char **)NULL);
			vec[2] = 0;
			break;
		case F_RGBA:
			*(unsigned *)b = ED_ParseColorField(value);
			break;
		case F_SCALE:
			ED_ParseScaleField(b, value, f->name, ent);
			break;
		case F_IGNORE:
			break;
		default:
			break;
	}
}

/*
 * Parses an edict out of the given string,
 * returning the new position. ed should be
 * a properly initialized empty edict.
 */
static char *
ED_ParseEdict(char *data, edict_t *ent)
{
	const char *ent_begin;
	qboolean init;

	if (!ent)
	{
		return NULL;
	}

	init = false;
	memset(&st, 0, sizeof(st));
	st.skyautorotate = 1;

	ent_begin = data;

	/* go through all the dictionary pairs */
	while (1)
	{
		const char *com_token;
		char keyname[256];

		/* parse key */
		com_token = COM_Parse(&data);

		if (com_token[0] == '}')
		{
			break;
		}

		if (!data)
		{
			gi.error("ED_ParseEntity: EOF without closing brace");
			break;
		}

		Q_strlcpy(keyname, com_token, sizeof(keyname));

		/* parse value */
		com_token = COM_Parse(&data);

		if (!data)
		{
			gi.error("%s: EOF without closing brace", __func__);
			break;
		}

		if (com_token[0] == '}')
		{
			gi.error("%s: closing brace without data", __func__);
			break;
		}

		init = true;

		/* keynames with a leading underscore are
		   used for utility comments, and are
		   immediately discarded by quake */
		if (keyname[0] == '_')
		{
			continue;
		}

		ED_ParseField(keyname, com_token, ent);

		/* Enable brush model animation only if provided */
		if (!strcmp(keyname, "bmodel_anim_start") ||
			!strcmp(keyname, "bmodel_anim_end"))
		{
			ent->bmodel_anim.enabled = true;
		}
	}

	if (!init)
	{
		memset(ent, 0, sizeof(*ent));
	}
	else
	{
		size_t ent_string_size;
		char *ent_str;

		ent_string_size = data - ent_begin;

		ent_str = gi.TagMalloc(ent_string_size, TAG_LEVEL);
		memcpy(ent_str, ent_begin, ent_string_size);
		ent_str[ent_string_size - 1] = 0;
		ent->ent_str = ent_str;
	}

	return data;
}

/*
 * Chain together all entities with a matching team field.
 *
 * All but the first will have the FL_TEAMSLAVE flag set.
 * All but the last will have the teamchain field set to the next one
 */
static void
G_FixTeams(void)
{
	edict_t *e, *e2, *chain;
	int i, j;
	int c, c2;

	c = 0;
	c2 = 0;

	for (i = 1, e = g_edicts + i; i < globals.num_edicts; i++, e++)
	{
		if (!e->inuse)
		{
			continue;
		}

		if (!e->team)
		{
			continue;
		}

		if (!strcmp(e->classname, "func_train"))
		{
			if (e->flags & FL_TEAMSLAVE)
			{
				chain = e;
				e->teammaster = e;
				e->teamchain = NULL;
				e->flags &= ~FL_TEAMSLAVE;
				c++;
				c2++;

				for (j = 1, e2 = g_edicts + j;
					 j < globals.num_edicts;
					 j++, e2++)
				{
					if (e2 == e)
					{
						continue;
					}

					if (!e2->inuse)
					{
						continue;
					}

					if (!e2->team)
					{
						continue;
					}

					if (!strcmp(e->team, e2->team))
					{
						c2++;
						chain->teamchain = e2;
						e2->teammaster = e;
						e2->teamchain = NULL;
						chain = e2;
						e2->flags |= FL_TEAMSLAVE;
						e2->movetype = MOVETYPE_PUSH;
						e2->speed = e->speed;
					}
				}
			}
		}
	}

	gi.dprintf("%i teams repaired with %d entities\n", c, c2);
}

static void
G_FindTeams(void)
{
	edict_t *e, *e2, *chain;
	int i, j;
	int c, c2;

	c = 0;
	c2 = 0;

	for (i = 1, e = g_edicts + i; i < globals.num_edicts; i++, e++)
	{
		if (!e->inuse)
		{
			continue;
		}

		if (!e->team)
		{
			continue;
		}

		if (e->flags & FL_TEAMSLAVE)
		{
			continue;
		}

		chain = e;
		e->teammaster = e;
		c++;
		c2++;

		for (j = i + 1, e2 = e + 1; j < globals.num_edicts; j++, e2++)
		{
			if (!e2->inuse)
			{
				continue;
			}

			if (!e2->team)
			{
				continue;
			}

			if (e2->flags & FL_TEAMSLAVE)
			{
				continue;
			}

			if (!strcmp(e->team, e2->team))
			{
				c2++;
				chain->teamchain = e2;
				e2->teammaster = e;
				chain = e2;
				e2->flags |= FL_TEAMSLAVE;
			}
		}
	}

	G_FixTeams();

	gi.dprintf("%i teams with %i entities.\n", c, c2);
}

static int
SpawnEntitiesCount(const char *entities)
{
	int num_ent;

	/* little more space for dynamicly created monsters */
	num_ent = 128;

	while(*entities)
	{
		if (*entities == '{')
		{
			num_ent ++;
		}

		entities++;
	}

	return num_ent;
}

/* inhibit entities from game based on cvars & spawnflags */
static qboolean
G_InhibitEntity(edict_t *ent)
{
	if (deathmatch->value)
	{
		if (ent->spawnflags & SPAWNFLAG_NOT_DEATHMATCH)
		{
			return true;
		}
	}
	else if (coop->value && !coop_baseq2->value)
	{
		if (ent->spawnflags & SPAWNFLAG_NOT_COOP)
		{
			return true;
		}

		/* stuff marked !easy & !med & !hard are coop only, all levels */
		if (!((ent->spawnflags & SPAWNFLAG_NOT_EASY) &&
			  (ent->spawnflags & SPAWNFLAG_NOT_MEDIUM) &&
			  (ent->spawnflags & SPAWNFLAG_NOT_HARD)))
		{
			if (((skill->value == SKILL_EASY) && (ent->spawnflags & SPAWNFLAG_NOT_EASY)) ||
				((skill->value == SKILL_MEDIUM) && (ent->spawnflags & SPAWNFLAG_NOT_MEDIUM)) ||
				(((skill->value == SKILL_HARD) || (skill->value == SKILL_HARDPLUS)) &&
				  (ent->spawnflags & SPAWNFLAG_NOT_HARD)))
			{
				return true;
			}
		}
	}
	else if (!coop->value && (ent->spawnflags & SPAWNFLAG_COOP_ONLY))
	{
		return true;
	}
	else
	{
		if (Spawn_CheckCoop_MapHacks(ent) || (
			((skill->value == SKILL_EASY) &&
			 (ent->spawnflags & SPAWNFLAG_NOT_EASY)) ||
			((skill->value == SKILL_MEDIUM) &&
			 (ent->spawnflags & SPAWNFLAG_NOT_MEDIUM)) ||
			(((skill->value == SKILL_HARD) ||
			  (skill->value == SKILL_HARDPLUS)) &&
			 (ent->spawnflags & SPAWNFLAG_NOT_HARD)))
			)
		{
			return true;
		}
	}

	return false;
}

/*
 * Creates a server's entity / program execution context by
 * parsing textual entity definitions out of an ent file.
 */
void
SpawnEntities(const char *mapname, char *entities, const char *spawnpoint)
{
	edict_t *ent;
	int inhibit;
	int i;
	float skill_level;

	if (!mapname || !entities || !spawnpoint)
	{
		return;
	}

	skill_level = floor(skill->value);

	skill_level = Q_clamp(skill_level, SKILL_EASY, SKILL_HARDPLUS);

	if (skill->value != skill_level)
	{
		gi.cvar_forceset("skill", va("%f", skill_level));
	}

	SaveClientData();

	ShutdownScripts(false);
	gi.FreeTags(TAG_LEVEL);

	ReinitGameEntities(SpawnEntitiesCount(entities));

	memset(&level, 0, sizeof(level));
	memset(g_edicts, 0, game.maxentities * sizeof(g_edicts[0]));
	G_ScreenFader_Reset();

	memset(skeletalJoints, 0, sizeof(skeletalJoints));
	memset(jointNodes, 0, sizeof(jointNodes));
	memset(classStatics, 0, sizeof(classStatics));
	memset(Cid_init, 0, sizeof(Cid_init));

	Q_strlcpy(level.mapname, mapname, sizeof(level.mapname));
	level.is_n64 = !strncmp(level.mapname, "q64/", 4);
	Q_strlcpy(game.spawnpoint, spawnpoint, sizeof(game.spawnpoint));

	/* set client fields on player ents */
	for (i = 0; i < game.maxclients; i++)
	{
		g_edicts[i + 1].client = game.clients + i;
	}

	ent = NULL;
	inhibit = 0;

	/* parse ents */
	while (1)
	{
		const char *com_token;

		/* parse the opening brace */
		com_token = COM_Parse(&entities);

		if (!entities)
		{
			break;
		}

		if (com_token[0] != '{')
		{
			gi.error("%s: found %s when expecting {", __func__, com_token);
			break;
		}

		if (!ent)
		{
			ent = g_edicts;
		}
		else
		{
			ent = G_Spawn();
		}

		entities = ED_ParseEdict(entities, ent);

		/* yet another map hack */
		if (!Q_stricmp(level.mapname, "command") &&
			!Q_stricmp(ent->classname, "trigger_once") &&
			!Q_stricmp(ent->model, "*27"))
		{
			ent->spawnflags &= ~SPAWNFLAG_NOT_HARD;
		}

		/* ahh, the joys of map hacks .. */
		if (!Q_stricmp(level.mapname, "rhangar2") &&
			!Q_stricmp(ent->classname, "func_door_rotating") &&
			ent->targetname && !Q_stricmp(ent->targetname, "t265"))
		{
			ent->spawnflags &= ~SPAWNFLAG_NOT_COOP;
		}

		if (!Q_stricmp(level.mapname, "rhangar2") &&
			!Q_stricmp(ent->classname, "trigger_always") &&
			ent->target && !Q_stricmp(ent->target, "t265"))
		{
			ent->spawnflags |= SPAWNFLAG_NOT_COOP;
		}

		if (!Q_stricmp(level.mapname, "rhangar2") &&
			!Q_stricmp(ent->classname, "func_wall") &&
			!Q_stricmp(ent->model, "*15"))
		{
			ent->spawnflags |= SPAWNFLAG_NOT_COOP;
		}

		/* remove things (except the world) from
		   different skill levels or deathmatch */
		if (ent != g_edicts)
		{
			if (G_InhibitEntity(ent))
			{
				G_FreeEdict(ent);
				inhibit++;
				continue;
			}

			// Check if it's a monster and if we're nomonster here...
			if (sv_nomonsters && sv_nomonsters->value && strstr(ent->classname, "monster_"))
			{
				gi.dprintf("monster '%s' not spawned.\n", ent->classname);

				G_FreeEdict(ent);
				inhibit++;
				continue;
			}

			ent->spawnflags &=
				~(SPAWNFLAG_NOT_EASY | SPAWNFLAG_NOT_MEDIUM |
				  SPAWNFLAG_NOT_HARD | SPAWNFLAG_COOP_ONLY |
				  SPAWNFLAG_NOT_COOP | SPAWNFLAG_NOT_DEATHMATCH);
		}

		ED_CallSpawn(ent);
	}

	/* in case the last entity in the entstring has spawntemp fields */
	memset(&st, 0, sizeof(st));

	gi.dprintf("%i entities inhibited.\n", inhibit);

	G_FindTeams();

	ConstructEntities();

	if (deathmatch->value)
	{
		if (randomrespawn && randomrespawn->value)
		{
			PrecacheForRandomRespawn();
		}
	}
	else
	{
		InitHintPaths();
	}

	if (deathmatch->value && gamerules && gamerules->value)
	{
		if (DMGame.PostInitSetup)
		{
			DMGame.PostInitSetup();
		}
	}

	if (ctf->value)
	{
		CTFSpawn();
	}

	AI_NewMap(); //JABot

	/* setup server-side shadow lights */
	setup_shadow_lights();
}

/* =================================================================== */

// EAX world preset types
enum
{
	EAX_GENERIC,
	EAX_ALL_STONE,
	EAX_ARENA,
	EAX_CITY_AND_SEWERS,
	EAX_CITY_AND_ALLEYS,
	EAX_FOREST,
	EAX_PSYCHOTIC,
};

typedef struct
{
	char	*level_name;
	int		default_preset;
} eax_level_info_t;

static eax_level_info_t eax_level_info[] = {
	{"ssdocks",			EAX_CITY_AND_SEWERS},
	{"sswarehouse",		EAX_CITY_AND_SEWERS},
	{"sstown",			EAX_CITY_AND_ALLEYS},
	{"sspalace",		EAX_CITY_AND_ALLEYS},
	{"dmireswamp",		EAX_CITY_AND_SEWERS},
	{"andhealer",		EAX_CITY_AND_SEWERS},
	{"andplaza",		EAX_CITY_AND_SEWERS},
	{"andslums",		EAX_CITY_AND_SEWERS},
	{"andacademic",		EAX_CITY_AND_SEWERS},
	{"kellcaves",		EAX_ALL_STONE},
	{"canyon",			EAX_ALL_STONE},
	{"hive1",			EAX_ALL_STONE},
	{"hive2",			EAX_ALL_STONE},
	{"gauntlet",		EAX_ALL_STONE},
	{"hivetrialpit",	EAX_ARENA},
	{"hivepriestess",	EAX_ALL_STONE},
	{"oglemine1",		EAX_ALL_STONE},
	{"oglemine2",		EAX_ALL_STONE},
	{"dungeon",			EAX_CITY_AND_ALLEYS},
	{"cloudhub",		EAX_CITY_AND_ALLEYS},
	{"cloudlabs",		EAX_CITY_AND_ALLEYS},
	{"cloudquarters",	EAX_CITY_AND_ALLEYS},
	{"cloudsanctum",	EAX_CITY_AND_ALLEYS},
	{"tutorial",		EAX_CITY_AND_ALLEYS},
	{"tutorial2",		EAX_CITY_AND_ALLEYS},
	{"dmandoria",		EAX_CITY_AND_ALLEYS},
	{"dmhive",			EAX_ALL_STONE},
	{"dmcanyon",		EAX_ALL_STONE},
	{"dmcloud",			EAX_CITY_AND_ALLEYS},
};

#define MAX_CURRENT_LEVELS (sizeof(eax_level_info) / sizeof(*eax_level_info))

//===================================================================

#if 0
	// cursor positioning
	xl <value>
	xr <value>
	yb <value>
	yt <value>

	// drawing
	statpic <name>
	pic <stat>
	num <fieldwidth> <stat>
	string <stat>

	// control
	if <stat>
	ifeq <stat> <value>
	ifbit <stat> <value>
	endif

#endif

static char *single_statusbar =
"yb	-74 "
"xl 16 "		// green mana
"bar 8 16 60 "

"yb -44 "

"xl	40 "
"pic 4 "		// Weapon

"xl 76 "		// Ammo
"pic 2 "
"am "

"xr -152 "		// Armour
"pic 34 "
"arm "

"xr -112 "
"pic 0 "
"hnum "			// Health

"if 6 "
"yb -44 "
"xr -72 "
"pic 6 "		// Defence
"endif "

"yb	-74 "
"xr -32 "
"bar 11 16 60 "		// blue mana

" yt 16 "

"if 28 "
" xl 32 "
" bar 26 60 16 " 	// Lung time left
"endif "

"if 25 "
" xr -96 "
" bar 23 60 16 "	// Powerup time left
"endif "

"yt	16 "

"xc 0 "				// Inventory Puzzle Item 1
"pici 18 "

"xc 40 "			// Puzzle 2
"pici 19 "

"xc 80 "			// Puzzle 3
"pici 20 "

"xc 120 "			// Puzzle 4
"pici 21 "

"if 31 "
" xl 32 "
" gbar 29 "			// Boss Life Meter
"endif "
;

static char *dm_statusbar =
"yb	-74 "
"xl 16 "		// green mana
"bar 8 16 60 "

"yb -44 "

"xl	40 "
"pic 4 "		// Weapon

"xl 76 "		// Ammo
"pic 2 "
"am "

"xr -152 "		// Armour
"pic 34 "
"arm "

"xr -112 "
"pic 0 "
"hnum "			// Health

"yb -44 "
"xr -72 "
"pic 6 "		// Defence

"yb	-74 "
"xr -32 "
"bar 11 16 60 " // blue mana

" yt 16 "

"if 28 "
" xl 32 "
" bar 26 60 16 " // Lung time left
"endif "

"if 25 "
" xr -96 "
" bar 23 60 16 " // Powerup time left
"endif "
;

static char *roarke_statusbar =
	"yb	-70 "

/* health */
	"xl	3 "
	"pic 0 "
	"yb	-68 "
	"xl	35 "
	"hnum "

/* draw ammo value */
	"yb	-35 "
	"xl	3 "
	"pic 8 "
	"yb	-33 "
	"xl	35 "
	"num 3 9 "
	"yt	5 "
	"xr	-35 "
	"pic 31 "

/* selected item */
	"if 6 "
	"	yt	45 "
	"	xr	-70 "
	"	num	2	7 "
	"	xr	-35 "
	"	pic	6 "
	"endif "

/* chase camera */
	"if 16 "
	"	yb	-105 "
	"	xr	-35 "
	"	pic 16 "
	"endif "

/* ammo */
	"if 2 "
	"	yb	-70 "
	"	xr	-87 "
	"	anum "
	"	yb	-68 "
	"	xr	-35 "
	"	pic 2 "
	"endif "

/* armor */
	"if 4 "
	"	yb	-35 "
	"	xr	-87 "
	"	rnum "
	"	yb	-33 "
	"	xr	-35 "
	"	pic 4 "
	"endif "

/* selected item */
	"if 12 "
	"	xv	145 "
	"	yt 5 "
	"	pic 12 "
	"endif"
;

/*
 * QUAKED worldspawn (0 0 0) ? NOBODIES
 *
 * Only used for the world.
 *
 * NOBODIES - In DM, no bodies will be left behind by players- for maps with large amounts of visibility
 *
 *  "sky"       environment map name
 *	andoria
 *	desert
 *	hive
 *	sky1	- Night Sky
 *	storm
 *	swamp
 *	town
 *
 *  "skyaxis"	vector axis for rotating sky
 *  "skyrotate"	speed of rotation in degrees/second
 *  "sounds"	music cd track number
 *  "gravity"	800 is default gravity
 *  "message"	text to print at user logon
 *  "skinnum"		plague level for corvus: 0-2
 *  "cooptimeout"	time to wait (in seconds) for all clients to have joined a map in coop (default is 0).
 *  "scale"	EAX environment type for this map.
 *	0 EAX_GENERIC,
 *	1 EAX_ALL_STONE,
 *	2 EAX_ARENA,
 *	3 EAX_CITY_AND_SEWERS,
 *	4 EAX_CITY_AND_ALLEYS,
 *	5 EAX_FOREST,
 *	6 EAX_PSYCHOTIC,
 *
 * "offensive"		starting offensive weapons (flag bits):
 *	1		- swordstaff
 *	2		- fireball
 *	4		- hellstaff
 *	8		- magic missile array
 *	16	- red-rain bow
 *	32	- sphere of annihlation
 *	64	- phoenix bow
 *	128	- mace balls
 *	256	- firewall
 *
 * "defensive"		starting defensive weapons (flag bits):
 *	1		- ring of repulsion
 *	2		- lightning shield
 *	4		- teleport
 *	8		- morph ovum
 *	16	- meteor barrier
 */
void
SP_worldspawn(edict_t *ent)
{
	int	i;

	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_BSP;
	ent->inuse = true; /* since the world doesn't use G_Spawn() */
	ent->s.modelindex = MODELINDEX_WORLD; /* world model is always index 1 */

	/* --------------- */

	/* reserve some spots for dead
	   player bodies for coop / deathmatch */
	InitBodyQue();

	/* set configstrings for items */
	SetItemNames();

	if (st.nextmap)
	{
		Q_strlcpy(level.nextmap, st.nextmap, sizeof(level.nextmap));
	}

	/* make some data visible to the server */
	if (ent->message && ent->message[0])
	{
		Q_strlcpy(level.level_name, gi.LocalizationMessage(ent->message, NULL),
			sizeof(level.level_name));
		gi.configstring(CS_NAME, level.level_name);
	}
	else
	{
		Q_strlcpy(level.level_name, level.mapname, sizeof(level.level_name));
	}

	if (st.sky && st.sky[0])
	{
		gi.configstring(CS_SKY, st.sky);
	}
	else
	{
		gi.configstring(CS_SKY, "desert");
	}

	gi.configstring(CS_SKYROTATE, va("%f %d", st.skyrotate, st.skyautorotate));

	gi.configstring(CS_SKYAXIS, va("%f %f %f",
				st.skyaxis[0], st.skyaxis[1], st.skyaxis[2]));

	if (st.music && st.music[0])
	{
		gi.configstring(CS_CDTRACK, st.music);
	}
	else
	{
		gi.configstring(CS_CDTRACK, va("%i", ent->sounds));
	}

	gi.configstring(CS_MAXCLIENTS, va("%i", (int)(maxclients->value)));

	/* status bar program */
	if (deathmatch->value)
	{
		if (ctf->value)
		{
			gi.configstring(CS_STATUSBAR, ctf_statusbar);
			CTFPrecache();
		}
		else
		{
			gi.configstring(CS_STATUSBAR, dm_statusbar);
		}
	}
	else
	{
		if (!strcmp(g_game->string, "roarke")) /* DoD */
		{
			gi.configstring(CS_STATUSBAR, roarke_statusbar);
		}
		else
		{
			gi.configstring(CS_STATUSBAR, single_statusbar);
		}
	}

	if ((ent->spawnflags & 1) && (deathmatch->value || coop->value))
	{
		level.body_que = -1;
	}

	/* this is a tremendous hack, but given the state of the code at this point, there is no other way to do this. */
	for (i = 0; i < MAX_CURRENT_LEVELS; i++)
	{
		// search through all the currently defined world maps, looking for names, so we can set
		// the EAX default sound type for this level.
		if (!Q_stricmp(eax_level_info[i].level_name, level.mapname))
		{
			int eax_preset = -1;

			// keep in sync with openal
			switch (eax_level_info[i].default_preset)
			{
				case EAX_GENERIC: eax_preset = 0; break;
				case EAX_ALL_STONE: eax_preset = 13; break;
				case EAX_ARENA: eax_preset = 9; break;
				case EAX_CITY_AND_SEWERS: eax_preset = 16; break;
				case EAX_CITY_AND_ALLEYS: eax_preset = 14; break;
				case EAX_FOREST: eax_preset = 15; break;
				case EAX_PSYCHOTIC: eax_preset = 25; break;
			}

			gi.cvar_set("s_reverb_preset", va("%i", eax_preset));

			break;
		}
	}

	/* if we didn't find it in the current level list, lets just set it to generic */
	if (i == MAX_CURRENT_LEVELS)
	{
		gi.cvar_set("s_reverb_preset", "0");
	}

	// Starting weapons for players entering a coop game.
	level.offensive_weapons=(!st.offensive)?0:st.offensive;
	level.defensive_weapons=(!st.defensive)?0:st.defensive;

	// Save away cooptimeout so it is accessible to the server (SV_) functions.
	{
		char tmp[10];
		Com_sprintf (tmp, sizeof(tmp), "%d", (!st.cooptimeout)?0:st.cooptimeout);
		gi.cvar_set("sv_cooptimeout", tmp);
	}

	if (st.start_items && *st.start_items)
	{
		level.start_items = st.start_items;
	}
	else
	{
		level.start_items = NULL;
	}

	/* --------------- */

	/* help icon for statusbar */
	gi.imageindex("i_help");
	if (!strcmp(g_game->string, "roarke")) /* DoD */
	{
		level.pic_health = gi.imageindex("i_life");
	}
	else
	{
		level.pic_health = gi.imageindex("i_health");
	}

	if (!st.gravity)
	{
		gi.cvar_set("sv_gravity", "675");
	}
	else
	{
		gi.cvar_set("sv_gravity", st.gravity);
	}

	sv_friction = gi.cvar ("sv_friction", "1600.0", 0);

	/* Setup light animation tables. 'a'
	   is total darkness, 'z' is doublebright. */

	/* 0 normal */
	gi.configstring(CS_LIGHTS + 0, "m");

	/* 1 FLICKER (first variety) */
	gi.configstring(CS_LIGHTS + 1, "mmnmmommommnonmmonqnmmo");

	/* 2 SLOW STRONG PULSE */
	gi.configstring(CS_LIGHTS + 2, "abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba");

	/* 3 CANDLE (first variety) */
	gi.configstring(CS_LIGHTS + 3, "mmmmmaaaaammmmmaaaaaabcdefgabcdefg");

	/* 4 FAST STROBE */
	gi.configstring(CS_LIGHTS + 4, "mamamamamama");

	/* 5 GENTLE PULSE 1 */
	gi.configstring(CS_LIGHTS + 5, "jklmnopqrstuvwxyzyxwvutsrqponmlkj");

	/* 6 FLICKER (second variety) */
	gi.configstring(CS_LIGHTS + 6, "nmonqnmomnmomomno");

	/* 7 CANDLE (second variety) */
	gi.configstring(CS_LIGHTS + 7, "mmmaaaabcdefgmmmmaaaammmaamm");

	/* 8 CANDLE (third variety) */
	gi.configstring(CS_LIGHTS + 8, "mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa");

	/* 9 SLOW STROBE (fourth variety) */
	gi.configstring(CS_LIGHTS + 9, "aaaaaaaazzzzzzzz");

	/* 10 FLUORESCENT FLICKER */
	gi.configstring(CS_LIGHTS + 10, "mmamammmmammamamaaamammma");

	/* 11 SLOW PULSE NOT FADE TO BLACK */
	gi.configstring(CS_LIGHTS + 11, "abcdefghijklmnopqrrqponmlkjihgfedcba");

	/* styles 32-62 are assigned by the light program for switchable lights */

	/* 63 testing */
	gi.configstring(CS_LIGHTS + 63, "a");
}

/*
 * Monster spawning code:
 * Used by the carrier, the medic_commander, and the black widow
 *
 * The sequence to create a flying monster is:
 *  FindSpawnPoint - tries to find suitable spot to spawn the monster in
 *  CreateFlyMonster  - this verifies the point as good and creates the monster
 *
 * To create a ground walking monster:
 *  FindSpawnPoint - same thing
 *  CreateGroundMonster - this checks the volume and makes sure the floor under the volume is suitable
 */

static edict_t *
CreateMonster(const vec3_t origin, const vec3_t angles, const char *classname)
{
	edict_t *newEnt;

	if (!classname)
	{
		return NULL;
	}

	newEnt = G_Spawn();

	VectorCopy(origin, newEnt->s.origin);
	VectorCopy(angles, newEnt->s.angles);
	newEnt->classname = ED_NewString(classname, true, TAG_LEVEL);
	newEnt->monsterinfo.aiflags |= AI_DO_NOT_COUNT;

	VectorSet(newEnt->gravityVector, 0, 0, -1);
	ED_CallSpawn(newEnt);
	newEnt->s.renderfx |= RF_IR_VISIBLE;

	return newEnt;
}

static void
DetermineBBox(const char *classname, vec3_t mins, vec3_t maxs)
{
	edict_t *newEnt;

	if (!classname)
	{
		return;
	}

	newEnt = G_Spawn();

	VectorCopy(vec3_origin, newEnt->s.origin);
	VectorCopy(vec3_origin, newEnt->s.angles);
	newEnt->classname = ED_NewString(classname, true, TAG_LEVEL);
	newEnt->monsterinfo.aiflags |= AI_DO_NOT_COUNT;

	ED_CallSpawn(newEnt);

	if (mins)
	{
		VectorCopy(newEnt->mins, mins);
	}

	if (maxs)
	{
		VectorCopy(newEnt->maxs, maxs);
	}

	G_FreeEdict(newEnt);
}

edict_t *
CreateFlyMonster(vec3_t origin, vec3_t angles, vec3_t mins,
		vec3_t maxs, const char *classname)
{
	if (!classname)
	{
		return NULL;
	}

	if (!mins || !maxs ||
		VectorCompare(mins, vec3_origin) || VectorCompare(maxs, vec3_origin))
	{
		DetermineBBox(classname, mins, maxs);
	}

	if (!CheckSpawnPoint(origin, mins, maxs))
	{
		return NULL;
	}

	return CreateMonster(origin, angles, classname);
}

edict_t *
CreateGroundMonster(const vec3_t origin, const vec3_t angles, const vec3_t entMins,
		const vec3_t entMaxs, const char *classname, int height)
{
	edict_t *newEnt;
	vec3_t mins, maxs;

	if (!classname)
	{
		return NULL;
	}

	/* if they don't provide us a bounding box, figure it out */
	if (!entMins || !entMaxs || VectorCompare(entMins,
				vec3_origin) || VectorCompare(entMaxs, vec3_origin))
	{
		DetermineBBox(classname, mins, maxs);
	}
	else
	{
		VectorCopy(entMins, mins);
		VectorCopy(entMaxs, maxs);
	}

	/* check the ground to make sure it's there, it's relatively flat, and it's not toxic */
	if (!CheckGroundSpawnPoint(origin, mins, maxs, height, -1))
	{
		return NULL;
	}

	newEnt = CreateMonster(origin, angles, classname);

	if (!newEnt)
	{
		return NULL;
	}

	return newEnt;
}

qboolean
FindSpawnPoint(vec3_t startpoint, const vec3_t mins, const vec3_t maxs,
		vec3_t spawnpoint, float maxMoveUp)
{
	trace_t tr;

	tr = gi.trace(startpoint, mins, maxs, startpoint,
			NULL, MASK_MONSTERSOLID | CONTENTS_PLAYERCLIP);

	if ((tr.startsolid || tr.allsolid) || (tr.ent != world))
	{
		vec3_t top;

		VectorCopy(startpoint, top);
		top[2] += maxMoveUp;

		tr = gi.trace(top, mins, maxs, startpoint, NULL, MASK_MONSTERSOLID);

		if (tr.startsolid || tr.allsolid)
		{
			return false;
		}
		else
		{
			VectorCopy(tr.endpos, spawnpoint);
			return true;
		}
	}
	else
	{
		VectorCopy(startpoint, spawnpoint);
		return true;
	}
}

qboolean
CheckSpawnPoint(const vec3_t origin, const vec3_t mins, const vec3_t maxs)
{
	trace_t tr;

	if (!mins || !maxs ||
		VectorCompare(mins, vec3_origin) || VectorCompare(maxs, vec3_origin))
	{
		return false;
	}

	tr = gi.trace(origin, mins, maxs, origin, NULL, MASK_MONSTERSOLID);

	if (tr.startsolid || tr.allsolid)
	{
		return false;
	}

	if (tr.ent != world)
	{
		return false;
	}

	return true;
}

qboolean
CheckGroundSpawnPoint(const vec3_t origin, const vec3_t entMins, const vec3_t entMaxs,
		float height, float gravity)
{
	trace_t tr;
	vec3_t start, stop;
	vec3_t mins, maxs;
	int x, y;
	float mid, bottom;

	if (!CheckSpawnPoint(origin, entMins, entMaxs))
	{
		return false;
	}

	VectorCopy(origin, stop);
	stop[2] = origin[2] + entMins[2] - height;

	tr = gi.trace(origin, entMins, entMaxs, stop,
			NULL, MASK_MONSTERSOLID | MASK_WATER);

	if ((tr.fraction < 1) && (tr.contents & MASK_MONSTERSOLID))
	{
		/* first, do the midpoint trace */
		VectorAdd(tr.endpos, entMins, mins);
		VectorAdd(tr.endpos, entMaxs, maxs);

		/* first, do the easy flat check */
		if (gravity > 0)
		{
			start[2] = maxs[2] + 1;
		}
		else
		{
			start[2] = mins[2] - 1;
		}

		for (x = 0; x <= 1; x++)
		{
			for (y = 0; y <= 1; y++)
			{
				start[0] = x ? maxs[0] : mins[0];
				start[1] = y ? maxs[1] : mins[1];

				if (gi.pointcontents(start) != CONTENTS_SOLID)
				{
					goto realcheck;
				}
			}
		}

		/* if it passed all four above checks, we're done */
		return true;

	realcheck:

		/* check it for real */
		start[0] = stop[0] = (mins[0] + maxs[0]) * 0.5;
		start[1] = stop[1] = (mins[1] + maxs[1]) * 0.5;
		start[2] = mins[2];

		tr = gi.trace(start, vec3_origin, vec3_origin,
				stop, NULL, MASK_MONSTERSOLID);

		if (tr.fraction == 1.0)
		{
			return false;
		}

		if (gravity < 0)
		{
			start[2] = mins[2];
			stop[2] = start[2] - (STEPSIZE * 2);
			mid = bottom = tr.endpos[2] + entMins[2];
		}
		else
		{
			start[2] = maxs[2];
			stop[2] = start[2] + (STEPSIZE * 2);
			mid = bottom = tr.endpos[2] - entMaxs[2];
		}

		for (x = 0; x <= 1; x++)
		{
			for (y = 0; y <= 1; y++)
			{
				start[0] = stop[0] = x ? maxs[0] : mins[0];
				start[1] = stop[1] = y ? maxs[1] : mins[1];

				tr = gi.trace(start, vec3_origin, vec3_origin,
						stop, NULL, MASK_MONSTERSOLID);

				if (gravity > 0)
				{
					if ((tr.fraction != 1.0) && (tr.endpos[2] < bottom))
					{
						bottom = tr.endpos[2];
					}

					if ((tr.fraction == 1.0) || (tr.endpos[2] - mid > STEPSIZE))
					{
						return false;
					}
				}
				else
				{
					if ((tr.fraction != 1.0) && (tr.endpos[2] > bottom))
					{
						bottom = tr.endpos[2];
					}

					if ((tr.fraction == 1.0) || (mid - tr.endpos[2] > STEPSIZE))
					{
						return false;
					}
				}
			}
		}

		return true; /* we can land on it, it's ok */
	}

	/* otherwise, it's either water (bad) or not
	 * there (too far) if we're here, it's bad below */
	return false;
}

void
spawngrow_think(edict_t *self)
{
	int i;

	if (!self)
	{
		return;
	}

	for (i = 0; i < 2; i++)
	{
		self->s.angles[PITCH] = frandk() * 360;
		self->s.angles[YAW] = frandk() * 360;
		self->s.angles[ROLL] = frandk() * 360;
	}

	if ((level.time < self->wait) && (self->s.frame < 2))
	{
		self->s.frame++;
	}

	if (level.time >= self->wait)
	{
		if (self->s.effects & EF_SPHERETRANS)
		{
			G_FreeEdict(self);
			return;
		}
		else if (self->s.frame > 0)
		{
			self->s.frame--;
		}
		else
		{
			G_FreeEdict(self);
			return;
		}
	}

	self->nextthink += FRAMETIME;
}

void
SpawnGrow_Spawn(const vec3_t startpos, int size)
{
	edict_t *ent;
	int i;
	float lifespan;

	ent = G_Spawn();
	VectorCopy(startpos, ent->s.origin);

	for (i = 0; i < 2; i++)
	{
		ent->s.angles[PITCH] = frandk() * 360;
		ent->s.angles[YAW] = frandk() * 360;
		ent->s.angles[ROLL] = frandk() * 360;
	}

	ent->solid = SOLID_NOT;
	ent->s.renderfx = RF_IR_VISIBLE;
	ent->movetype = MOVETYPE_NONE;
	ent->classname = "spawngro";

	if (size <= 1)
	{
		lifespan = SPAWNGROW_LIFESPAN;
		ent->s.modelindex = gi.modelindex("models/items/spawngro2/tris.md2");
	}
	else if (size == 2)
	{
		ent->s.modelindex = gi.modelindex("models/items/spawngro3/tris.md2");
		lifespan = 2;
	}
	else
	{
		ent->s.modelindex = gi.modelindex("models/items/spawngro/tris.md2");
		lifespan = SPAWNGROW_LIFESPAN;
	}

	ent->think = spawngrow_think;

	ent->wait = level.time + lifespan;
	ent->nextthink = level.time + FRAMETIME;

	if (size != 2)
	{
		ent->s.effects |= EF_SPHERETRANS;
	}

	gi.linkentity(ent);
}

void
widowlegs_think(edict_t *self)
{
	vec3_t offset;
	vec3_t point;
	vec3_t f, r, u;

	if (!self)
	{
		return;
	}

	if (self->s.frame == 17)
	{
		VectorSet(offset, 11.77, -7.24, 23.31);
		AngleVectors(self->s.angles, f, r, u);
		G_ProjectSource2(self->s.origin, offset, f, r, u, point);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_EXPLOSION1);
		gi.WritePosition(point);
		gi.multicast(point, MULTICAST_ALL);
		ThrowSmallStuff(self, point);
	}

	if (self->s.frame < MAX_LEGSFRAME)
	{
		self->s.frame++;
		self->nextthink = level.time + FRAMETIME;
		return;
	}
	else if (self->wait == 0)
	{
		self->wait = level.time + LEG_WAIT_TIME;
	}

	if (level.time > self->wait)
	{
		AngleVectors(self->s.angles, f, r, u);

		VectorSet(offset, -65.6, -8.44, 28.59);
		G_ProjectSource2(self->s.origin, offset, f, r, u, point);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_EXPLOSION1);
		gi.WritePosition(point);
		gi.multicast(point, MULTICAST_ALL);
		ThrowSmallStuff(self, point);

		ThrowWidowGibSized(self, "models/monsters/blackwidow/gib1/tris.md2",
				80 + (int)(random() * 20.0), GIB_METALLIC, point, 0, true);
		ThrowWidowGibSized(self, "models/monsters/blackwidow/gib2/tris.md2",
				80 + (int)(random() * 20.0), GIB_METALLIC, point, 0, true);

		VectorSet(offset, -1.04, -51.18, 7.04);
		G_ProjectSource2(self->s.origin, offset, f, r, u, point);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_EXPLOSION1);
		gi.WritePosition(point);
		gi.multicast(point, MULTICAST_ALL);
		ThrowSmallStuff(self, point);

		ThrowWidowGibSized(self, "models/monsters/blackwidow/gib1/tris.md2",
				80 + (int)(random() * 20.0), GIB_METALLIC, point, 0, true);
		ThrowWidowGibSized(self, "models/monsters/blackwidow/gib2/tris.md2",
				80 + (int)(random() * 20.0), GIB_METALLIC, point, 0, true);
		ThrowWidowGibSized(self, "models/monsters/blackwidow/gib3/tris.md2",
				80 + (int)(random() * 20.0), GIB_METALLIC, point, 0, true);

		G_FreeEdict(self);
		return;
	}

	if ((level.time > (self->wait - 0.5)) && (self->count == 0))
	{
		self->count = 1;
		AngleVectors(self->s.angles, f, r, u);

		VectorSet(offset, 31, -88.7, 10.96);
		G_ProjectSource2(self->s.origin, offset, f, r, u, point);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_EXPLOSION1);
		gi.WritePosition(point);
		gi.multicast(point, MULTICAST_ALL);

		VectorSet(offset, -12.67, -4.39, 15.68);
		G_ProjectSource2(self->s.origin, offset, f, r, u, point);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_EXPLOSION1);
		gi.WritePosition(point);
		gi.multicast(point, MULTICAST_ALL);

		self->nextthink = level.time + FRAMETIME;
		return;
	}

	self->nextthink = level.time + FRAMETIME;
}

void
Widowlegs_Spawn(const vec3_t startpos, vec3_t angles)
{
	edict_t *ent;

	ent = G_Spawn();
	VectorCopy(startpos, ent->s.origin);
	VectorCopy(angles, ent->s.angles);
	ent->solid = SOLID_NOT;
	ent->s.renderfx = RF_IR_VISIBLE;
	ent->movetype = MOVETYPE_NONE;
	ent->classname = "widowlegs";

	ent->s.modelindex = gi.modelindex("models/monsters/legs/tris.md2");
	ent->think = widowlegs_think;

	ent->nextthink = level.time + FRAMETIME;
	gi.linkentity(ent);
}

static char *
DynamicStringParse(char *line, char *field, int size, char separator)
{
	const char *current_section;
	char *next_section;

	/* search line end */
	current_section = line;
	next_section = strchr(line, separator);
	if (next_section)
	{
		*next_section = 0;
		line = next_section + 1;
	}

	/* copy current line state */
	Q_strlcpy(field, current_section, size);

	return line;
}

static char *
DynamicIntParse(char *line, int *field, char separator)
{
	char *next_section;

	next_section = strchr(line, separator);
	if (next_section)
	{
		*next_section = 0;
		*field = (int)strtol(line, (char **)NULL, 10);
		line = next_section + 1;
	}

	return line;
}

static char *
DynamicFloatParse(char *line, float *field, int size, char separator)
{
	int i;

	for (i = 0; i < size; i++)
	{
		const char *current_section;
		char *next_section;

		current_section = line;
		next_section = strchr(line, separator);
		if (next_section)
		{
			*next_section = 0;
			line = next_section + 1;
		}
		field[i] = (float)strtod(current_section, (char **)NULL);
	}
	return line;
}

static char *
DynamicSkipParse(char *line, int size, char separator)
{
	int i;

	for (i = 0; i < size; i++)
	{
		char *next_section;

		next_section = strchr(line, separator);
		if (next_section)
		{
			*next_section = 0;
			line = next_section + 1;
		}
	}
	return line;
}

static int
DynamicSort(const void *p1, const void *p2)
{
	const dynamicentity_t *ent1, *ent2;

	ent1 = (dynamicentity_t*)p1;
	ent2 = (dynamicentity_t*)p2;
	return Q_stricmp(ent1->classname, ent2->classname);
}

static void
DynamicSpawnInit(void)
{
	char *buf_ent, *buf_ai, *raw;
	int len_ent, len_ai, curr_pos;

	buf_ent = NULL;
	len_ent = 0;
	buf_ai = NULL;
	len_ai = 0;

	dynamicentities = NULL;
	ndynamicentities = 0;

	/* load the aidata file */
	len_ai = gi.LoadFile("aidata.vsc", (void **)&raw);
	if (len_ai > 1)
	{
		if (len_ai > 4 && !strncmp(raw, "CVSC", 4))
		{
			len_ai -= 4;
			buf_ai = malloc(len_ai + 1);
			if (buf_ai)
			{
				int i;

				memcpy(buf_ai, raw + 4, len_ai);

				for (i = 0; i < len_ai; i++)
				{
					buf_ai[i] = buf_ai[i] ^ 0x96;
				}

				buf_ai[len_ai] = 0;
			}
		}
		gi.FreeFile(raw);
	}

	/* load the file */
	len_ent = gi.LoadFile("models/entity.dat", (void **)&raw);
	if (len_ent > 1)
	{
		buf_ent = malloc(len_ent + 1);
		if (!buf_ent)
		{
			gi.dprintf("%s: cant allocate buffer for entities list\n", __func__);
		}
		else
		{
			memcpy(buf_ent, raw, len_ent);
			buf_ent[len_ent] = 0;
		}

		gi.FreeFile(raw);
	}

	/* aidata definition lines count */
	if (buf_ai)
	{
		char *curr;

		/* get lines count */
		curr = buf_ai;
		while (*curr)
		{
			size_t linesize = 0;

			linesize = strcspn(curr, "\n\r");
			if (*curr != '\n' && *curr != '\r' && *curr != ',')
			{
				ndynamicentities ++;
			}

			curr += linesize;
			if (curr >= (buf_ai + len_ai))
			{
				break;
			}
			/* skip our endline */
			curr++;
		}
	}

	/* entitiyty definition lines count */
	if (buf_ent)
	{
		char *curr;

		/* get lines count */
		curr = buf_ent;
		while (*curr)
		{
			size_t linesize = 0;

			linesize = strcspn(curr, "\n\r");
			if (strncmp(curr, "//", 2) &&
				*curr != '\n' && *curr != '\r' && *curr != ';')
			{
				ndynamicentities ++;
			}
			curr += linesize;
			if (curr >= (buf_ent + len_ent))
			{
				break;
			}
			/* skip our endline */
			curr++;
		}
	}

	if (ndynamicentities)
	{
		dynamicentities = malloc(ndynamicentities * sizeof(*dynamicentities));
		if (!dynamicentities)
		{
			ndynamicentities = 0;
			free(buf_ent);
			free(buf_ai);
			gi.error("%s: Can't allocate memory for dynamicentities\n");
			return;
		}

		memset(dynamicentities, 0, ndynamicentities * sizeof(*dynamicentities));
	}
	curr_pos = 0;

	if (buf_ai)
	{
		char *curr;

		/* get lines count */
		curr = buf_ai;
		while (*curr)
		{
			size_t linesize = 0;

			if (curr_pos >= ndynamicentities)
			{
				break;
			}

			/* skip empty */
			linesize = strspn(curr, "\n\r\t ");
			curr += linesize;

			/* mark end line */
			linesize = strcspn(curr, "\n\r");
			curr[linesize] = 0;

			if (*curr &&  *curr != '\n' && *curr != '\r' && *curr != ',')
			{
				char *line, scale[MAX_QPATH];

				line = curr;
				line = DynamicStringParse(line, dynamicentities[curr_pos].classname, MAX_QPATH, ',');
				line = DynamicStringParse(line, dynamicentities[curr_pos].model_path,
					sizeof(dynamicentities[curr_pos].model_path), ',');
				/* Skipped: audio file definition */
				line = DynamicSkipParse(line, 1, ',');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].health, ',');
				/*
				 * Skipped:
					 * basehealth
					 * elasticity
				*/
				line = DynamicSkipParse(line, 2, ',');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].mass, ',');
				/* Skipped: angle speed */
				line = DynamicSkipParse(line, 1, ',');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].mins, 3, ',');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].maxs, 3, ',');
				line = DynamicStringParse(line, scale, MAX_QPATH, ',');
				/* parse to 3 floats */
				DynamicFloatParse(scale, dynamicentities[curr_pos].scale, 3, ' ');
				/*
				 * Ignored fields:
					* active distance
					* attack distance
					* jump attack distance
					* upward velocity
				*/
				line = DynamicSkipParse(line, 4, ',');
				line = DynamicFloatParse(line, &dynamicentities[curr_pos].run_speed, 1, ',');
				line = DynamicFloatParse(line, &dynamicentities[curr_pos].walk_speed, 1, ',');
				/*
				 * Ignored fields:
					* attack speed
					* fov
				 */
				line = DynamicSkipParse(line, 2, ',');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].damage_aim, 3, ',');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].damage, ',');
				DynamicIntParse(line, &dynamicentities[curr_pos].damage_range, ',');
				/*
				 * Ignored fields:
					* spread x
					* spread z
					* speed
					* distance
					* X weapon2Offset
					* Y weapon2Offset
					* Z weapon2Offset
					* base damage
					* random damage
					* spread x
					* spread z
					* speed
					* distance
					* X weapon3Offset
					* Y weapon3Offset
					* Z weapon3Offset
					* base damage
					* random damage
					* spread x
					* spread z
					* speed
					* distance
					* min attenuation
					* max attenuation
				 */

				/* Fix path */
				Q_replacebackslash(dynamicentities[curr_pos].model_path);

				/* go to next row */
				curr_pos ++;
			}

			curr += linesize;
			if (curr >= (buf_ai + len_ai))
			{
				break;
			}

			/* skip our endline */
			curr++;
		}
		free(buf_ai);
	}

	/* load definitons count */
	if (buf_ent)
	{
		char *curr;

		/* get lines count */
		curr = buf_ent;
		while (*curr)
		{
			size_t linesize = 0;

			if (curr_pos >= ndynamicentities)
			{
				break;
			}

			/* skip empty */
			linesize = strspn(curr, "\n\r\t ");
			curr += linesize;

			/* mark end line */
			linesize = strcspn(curr, "\n\r");
			curr[linesize] = 0;

			if (*curr && strncmp(curr, "//", 2) &&
				*curr != '\n' && *curr != '\r' && *curr != ';')
			{
				char *line;
				char gib_type[MAX_QPATH] = {0};

				line = curr;
				line = DynamicStringParse(line, dynamicentities[curr_pos].classname, MAX_QPATH, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].model_path,
					sizeof(dynamicentities[curr_pos].model_path), '|');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].scale, 3, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].entity_type, MAX_QPATH, '|');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].mins, 3, '|');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].maxs, 3, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].noshadow, MAX_QPATH, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].solidflag, '|');
				line = DynamicFloatParse(line, &dynamicentities[curr_pos].walk_speed, 1, '|');
				line = DynamicFloatParse(line, &dynamicentities[curr_pos].run_speed, 1, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].speed, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].lighting, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].blending, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].target_sequence, MAX_QPATH, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].misc_value, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].no_mip, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].spawn_sequence, MAX_QPATH, '|');
				line = DynamicStringParse(line, dynamicentities[curr_pos].description, MAX_QPATH, '|');
				/* Additional field for cover for color from QUAKED */
				line = DynamicFloatParse(line, dynamicentities[curr_pos].color, 3, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].health, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].mass, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].damage, '|');
				line = DynamicIntParse(line, &dynamicentities[curr_pos].damage_range, '|');
				line = DynamicFloatParse(line, dynamicentities[curr_pos].damage_aim, 3, '|');
				line = DynamicStringParse(line, gib_type, MAX_QPATH, '|');
				DynamicIntParse(line, &dynamicentities[curr_pos].gib_health, '|');

				dynamicentities[curr_pos].gib = DynamicSpawnGibFromName(gib_type);

				/* Fix path */
				Q_replacebackslash(dynamicentities[curr_pos].model_path);

				/* go to next row */
				curr_pos ++;
			}
			curr += linesize;
			if (curr >= (buf_ent + len_ent))
			{
				break;
			}
			/* skip our endline */
			curr++;
		}

		free(buf_ent);
	}

	/* save last used position */
	ndynamicentities = curr_pos;

	if (!curr_pos)
	{
		return;
	}

	gi.dprintf("Found %d dynamic definitions\n", ndynamicentities);

	/* sort definitions */
	qsort(dynamicentities, ndynamicentities, sizeof(dynamicentity_t), DynamicSort);
}

gitem_t *
GetDynamicItems(int *count)
{
	size_t i, itemcount;
	gitem_t *items;

	*count = 0;

	if (!ndynamicentities || !dynamicentities)
	{
		return NULL;
	}

	itemcount = 0;

	for (i = 0; i < ndynamicentities; i++)
	{
		if (!strncmp(dynamicentities[i].classname, "item_", 5) ||
			!strncmp(dynamicentities[i].classname, "weapon_", 7) ||
			!strncmp(dynamicentities[i].classname, "key_", 4) ||
			!strncmp(dynamicentities[i].classname, "ammo_", 5))
		{
			itemcount++;
		}
	}

	if (!itemcount)
	{
		return NULL;
	}

	/* allocate */
	items = calloc(itemcount, sizeof(*items));
	if (!items)
	{
		gi.error("Can't allocate dynamic %d items\n", itemcount);
		return NULL;
	}

	itemcount = 0;

	for (i = 0; i < ndynamicentities; i++)
	{
		const char *classname;

		if (strncmp(dynamicentities[i].classname, "item_", 5) &&
			strncmp(dynamicentities[i].classname, "weapon_", 7) &&
			strncmp(dynamicentities[i].classname, "key_", 4) &&
			strncmp(dynamicentities[i].classname, "ammo_", 5))
		{
			/* looks as not item */
			continue;
		}

		if (!dynamicentities[i].model_path[0])
		{
			/* skip without model */
			continue;
		}

		if (StaticSpawnSearch(dynamicentities[i].classname))
		{
			/* has static spawn function */
			continue;
		}

		classname = dynamicentities[i].classname;

		/* Fix class names to sync with ED_CallSpawn */
		if (!strcmp(classname, "weapon_nailgun"))
		{
			classname = "weapon_etf_rifle";
		}
		else if (!strcmp(classname, "ammo_nails"))
		{
			classname = "ammo_flechettes";
		}
		else if (!strcmp(classname, "weapon_heatbeam"))
		{
			classname = "weapon_plasmabeam";
		}

		/* Could be dynamic item */
		items[itemcount].classname = classname;
		items[itemcount].world_model = dynamicentities[i].model_path;
		items[itemcount].pickup_name = dynamicentities[i].description;
		itemcount++;
	}

	*count = itemcount;
	return items;
}

static int
StaticSort(const void *p1, const void *p2)
{
	const spawn_t *ent1, *ent2;

	ent1 = (spawn_t*)p1;
	ent2 = (spawn_t*)p2;
	return Q_stricmp(ent1->name, ent2->name);
}

static void
StaticSpawnInit(void)
{
	const spawn_t *s;

	/* check count of spawn functions */
	for (s = spawns; s->name; s++)
	{
	}

	nstaticentities = s - spawns;

	gi.dprintf("Found %d static definitions\n", nstaticentities);

	/* sort definitions */
	qsort(spawns, nstaticentities, sizeof(spawn_t), StaticSort);
}

void
SpawnInit(void)
{
	StaticSpawnInit();
	DynamicSpawnInit();
}

void
SpawnFree(void)
{
	if (dynamicentities || ndynamicentities)
	{
		gi.dprintf("Free %d dynamic definitions\n", ndynamicentities);
		free(dynamicentities);
	}

	dynamicentities = NULL;
	ndynamicentities = 0;
}
