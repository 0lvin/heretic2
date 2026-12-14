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
 * Monster utility functions. While unused by the CTF code they must
 * persist here since most of the other game codes has ties to it.
 *
 * =======================================================================
 */

#include <limits.h>
#include "header/local.h"
#include "header/g_monster.h"
#include "monster/stats/stats.h"
#include "header/g_defaultmessagehandler.h"
#include "header/g_playstats.h"
#include "common/h2rand.h"
#include "header/g_hitlocation.h"
#include "header/mg_guide.h"

#define FALLDAMAGE_MODIFIER	8

qboolean defaultMonsterAlerted (edict_t *self, alertent_t *alerter, edict_t *enemy);
// ************************************************************************************************
// MonsterHealth
// -------------
// Returns the modified health for a monster based on the number of players who will be in a game.
// ************************************************************************************************

int
MonsterHealth(int health)
{
	if (skill->value > 1.0)
		health += (int)((float)health * (skill->value - 1.0) / 2.0);	// 150% on Armageddon (skill 3)

	return(health+(health*((game.maxclients-1)*0.25)));		// 175% with 4 players.
}

/*-------------------------------------------------------------------------
	DeadMsgHandler
-------------------------------------------------------------------------*/
void
DeadMsgHandler(edict_t *self, G_Message_t *msg)
{
	G_MsgReceiver_t receiver;

	if (msg->ID!=MSG_DEATH_PAIN)
		return;

	receiver = classStatics[self->classID].msgReceivers[msg->ID];

	if (receiver)
	{
		receiver(self, msg);
	}
	else
	{
		// if and when there are a good number of defaults, change the NULL to be an Empty
		// function, overall that should be faster to just always call the function then
		// do the check
		receiver = DefaultMessageReceivers[msg->ID];

		if (receiver)
		{
			DefaultMessageReceivers[msg->ID](self, msg);
		}
	}
}

/*-------------------------------------------------------------------------
	DyingMsgHandler

	Allows only dimemberment to still be called
-------------------------------------------------------------------------*/

void
DyingMsgHandler(edict_t *self, G_Message_t *msg)
{
	G_MsgReceiver_t receiver;

	if (msg->ID!=MSG_DISMEMBER)
		return;

	receiver = classStatics[self->classID].msgReceivers[msg->ID];

	if (receiver)
	{
		receiver(self, msg);
	}
	else
	{
		// if and when there are a good number of defaults, change the NULL to be an Empty
		// function, overall that should be faster to just always call the function then
		// do the check
		receiver = DefaultMessageReceivers[msg->ID];

		if (receiver)
		{
			DefaultMessageReceivers[msg->ID](self, msg);
		}
	}
}

/*-------------------------------------------------------------------------
	PauseTime
-------------------------------------------------------------------------*/
void
PauseTime(edict_t *self, float time)
{
	self->monsterinfo.pausetime = level.time + time;
}

static void
M_MonsterCatPos(edict_t *ent)
{
	vec3_t point;
	int cont;

//
// get waterlevel
//
	point[0] = ent->s.origin[0];
	point[1] = ent->s.origin[1];
	point[2] = ent->s.origin[2] + ent->mins[2] + 1;
	cont = gi.pointcontents (point);

	if (!(cont & MASK_WATER))
	{
		ent->waterlevel = WATER_NONE;
		ent->watertype = 0;
		return;
	}

	point[2] -= 1;
	ent->watertype = cont;
	ent->waterlevel = WATER_FEET;//below knees
	point[2] += ent->size[2] * 0.25;// quarter of way up
	cont = gi.pointcontents (point);
	if (!(cont & MASK_WATER))
		return;

	ent->waterlevel = WATER_WAIST;//between knees and head
	point[2] = ent->absmax[2];//over head
	cont = gi.pointcontents (point);
	if (cont & MASK_WATER)
		ent->waterlevel = WATER_UNDER;//all the way in
}

void monster_start_go(edict_t *self);

/* Monster weapons */

static void
monster_muzzleflash2(const edict_t *self, const vec3_t start, int flashtype)
{
	gi.WriteByte(svc_muzzleflash2);
	gi.WriteShort(self - g_edicts);
	if (flashtype < 255)
	{
		gi.WriteByte(flashtype);
	}
	else
	{
		/* hact to support effects 255 .. 511 */
		gi.WriteByte(255);
		gi.WriteByte(flashtype - 255);
	}
	gi.multicast(start, MULTICAST_PVS);
}

void
monster_fire_bullet(edict_t *self, vec3_t start, vec3_t dir, int damage,
		int kick, int hspread, int vspread, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_bullet(self, start, dir, damage, kick, hspread, vspread, MOD_UNKNOWN);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_shotgun(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
		int kick, int hspread, int vspread, int count, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_shotgun(self, start, aimdir, damage, kick, hspread,
			vspread, count, MOD_UNKNOWN);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_blaster(edict_t *self, const vec3_t start, const vec3_t dir, int damage,
		int speed, int flashtype, int effect)
{
	if (!self)
	{
		return;
	}

	fire_blaster(self, start, dir, damage, speed, effect, false);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_blueblaster(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
		int speed, int flashtype, int effect)
{
	if (!self)
	{
		return;
	}

	fire_blueblaster(self, start, aimdir, damage, speed, effect);

	monster_muzzleflash2(self, start, MZ_BLUEHYPERBLASTER);
}

void
monster_fire_blaster2(edict_t *self, vec3_t start, vec3_t dir, int damage,
		int speed, int flashtype, int effect)
{
	if (!self)
	{
		return;
	}

	fire_blaster2(self, start, dir, damage, speed, effect, false);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_ionripper(edict_t *self, vec3_t start, vec3_t dir, int damage,
		int speed, int flashtype, int effect)
{
	if (!self)
	{
		return;
	}

	fire_ionripper(self, start, dir, damage, speed, effect);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_heat(edict_t *self, vec3_t start, vec3_t dir, int damage,
		int speed, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_heat(self, start, dir, damage, speed, damage, damage);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_tracker(edict_t *self, vec3_t start, vec3_t dir, int damage,
		int speed, edict_t *enemy, int flashtype)
{
	if (!self || !enemy)
	{
		return;
	}

	fire_tracker(self, start, dir, damage, speed, enemy);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_heatbeam(edict_t *self, vec3_t start, vec3_t dir, vec3_t offset,
		int damage, int kick, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_heatbeam(self, start, dir, offset, damage, kick, true);

	monster_muzzleflash2(self, start, flashtype);
}

void
dabeam_hit(edict_t *self)
{
	edict_t *ignore;
	vec3_t start;
	vec3_t end;
	trace_t tr;

	if (!self)
	{
		return;
	}

	ignore = self;
	VectorCopy(self->s.origin, start);
	VectorMA(start, 2048, self->movedir, end);

	while (1)
	{
		tr = gi.trace(start, NULL, NULL, end, ignore,
				CONTENTS_SOLID | CONTENTS_MONSTER | CONTENTS_DEADMONSTER);

		if (!tr.ent)
		{
			break;
		}

		/* hurt it if we can */
		if ((tr.ent->takedamage) && !(tr.ent->flags & FL_IMMUNE_LASER) &&
			(tr.ent != self->owner))
		{
			T_Damage(tr.ent, self, self->owner, self->movedir, tr.endpos,
					vec3_origin, self->dmg, skill->value, DAMAGE_ENERGY,
					MOD_TARGET_LASER);
		}

		if (self->dmg < 0) /* healer ray */
		{
			/* when player is at 100 health
			   just undo health fix */
			if (tr.ent->client && (tr.ent->health > 100))
			{
				tr.ent->health += self->dmg;
			}
		}

		/* if we hit something that's not a monster or
		   player or is immune to lasers, we're done */
		if (!(tr.ent->svflags & SVF_MONSTER) && (!tr.ent->client))
		{
			if (self->spawnflags & 0x80000000)
			{
				self->spawnflags &= ~0x80000000;
				gi.WriteByte(svc_temp_entity);
				gi.WriteByte(TE_LASER_SPARKS);
				gi.WriteByte(10);
				gi.WritePosition(tr.endpos);
				gi.WriteDir(tr.plane.normal);
				gi.WriteByte(self->s.skinnum);
				gi.multicast(tr.endpos, MULTICAST_PVS);
			}

			break;
		}

		ignore = tr.ent;
		VectorCopy(tr.endpos, start);
	}

	VectorCopy(tr.endpos, self->s.old_origin);
	self->nextthink = level.time + 0.1;
	self->think = G_FreeEdict;
}

void
monster_dabeam(edict_t *self)
{
	vec3_t point;

	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->s.renderfx |= RF_BEAM | RF_TRANSLUCENT;
	self->s.modelindex = 1;

	self->s.frame = 2;

	if (self->owner->monsterinfo.aiflags & AI_MEDIC)
	{
		self->s.skinnum = 0xf3f3f1f1;
	}
	else
	{
		self->s.skinnum = 0xf2f2f0f0;
	}

	if (self->enemy)
	{
		vec3_t last_movedir;

		VectorCopy(self->movedir, last_movedir);
		VectorMA(self->enemy->absmin, 0.5, self->enemy->size, point);

		if (self->owner->monsterinfo.aiflags & AI_MEDIC)
		{
			point[0] += sin(level.time) * 8;
		}

		VectorSubtract(point, self->s.origin, self->movedir);
		VectorNormalize(self->movedir);

		if (!VectorCompare(self->movedir, last_movedir))
		{
			self->spawnflags |= 0x80000000;
		}
	}
	else
	{
		G_SetMovedir(self->s.angles, self->movedir);
	}

	self->think = dabeam_hit;
	self->nextthink = level.time + 0.1;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);
	gi.linkentity(self);

	self->spawnflags |= 0x80000001;
	self->svflags &= ~SVF_NOCLIENT;
}

void
monster_fire_grenade(edict_t *self, vec3_t start, vec3_t aimdir,
		int damage, int speed, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_grenade(self, start, aimdir, damage, speed, 2.5, damage + 40, true);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_rocket(edict_t *self, vec3_t start, vec3_t dir,
		int damage, int speed, int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_rocket(self, start, dir, damage, speed, damage + 20, damage);

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_railgun(edict_t *self, vec3_t start, vec3_t aimdir,
		int damage, int kick, int flashtype)
{
	if (!self)
	{
		return;
	}

	if (!(gi.pointcontents(start) & MASK_SOLID))
	{
		fire_rail(self, start, aimdir, damage, kick);
	}

	monster_muzzleflash2(self, start, flashtype);
}

void
monster_fire_bfg(edict_t *self, vec3_t start, vec3_t aimdir,
		int damage, int speed, int kick /* unused */, float damage_radius,
		int flashtype)
{
	if (!self)
	{
		return;
	}

	fire_bfg(self, start, aimdir, damage, speed, damage_radius);

	monster_muzzleflash2(self, start, flashtype);
}

/* Scale fire source to right place by scale */
void
M_ProjectFlashSource(const edict_t *self, const vec3_t offset, const vec3_t forward,
	const vec3_t right, vec3_t result)
{
	vec3_t scaled_offset;
	size_t i;

	VectorCopy(offset, scaled_offset);

	for (i = 0; i < 3; i++)
	{
		if (self->rrs.scale[i] > 0)
		{
			scaled_offset[i] *= self->rrs.scale[i];
		}
	}

	G_ProjectSource(self->s.origin, scaled_offset, forward, right, result);
}

/* ================================================================== */

/* Monster utility functions */

void
M_FliesOff(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.effects &= ~EF_FLIES;
	self->s.sound = 0;
}

void
M_FliesOn(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->waterlevel)
	{
		return;
	}

	self->s.effects |= EF_FLIES;
	self->s.sound = gi.soundindex("infantry/inflies1.wav");
	self->think = M_FliesOff;
	self->nextthink = level.time + 60;
}

void
M_FlyCheck(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->waterlevel)
	{
		return;
	}

	if (random() > 0.5)
	{
		return;
	}

	self->think = M_FliesOn;
	self->nextthink = level.time + 5 + 10 * random();
}

void
AttackFinished(edict_t *self, float time)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.attack_finished = level.time + time;
}

void
M_CheckGround(edict_t *ent)
{
	vec3_t point;
	trace_t trace;

	if (!ent)
	{
		return;
	}

	if (ent->flags & (FL_SWIM | FL_FLY))
	{
		return;
	}

	if (ent->velocity[2] >= 50)
	{
		return;
	}

	/* if the hull point one-quarter unit down
	   is solid the entity is on ground */
	point[0] = ent->s.origin[0];
	point[1] = ent->s.origin[1];
	point[2] = ent->s.origin[2] - 0.25;

	trace = gi.trace(ent->s.origin, ent->mins, ent->maxs, point,
			ent, MASK_MONSTERSOLID);

	/* check steepness */
	if (ent->gravityVector[2] < 0) /* normal gravity */
	{
		if ((trace.plane.normal[2] < 0.7) && !trace.startsolid)
		{
			ent->groundentity = NULL;
			return;
		}
	}
	else /* inverted gravity */
	{
		if ((trace.plane.normal[2] > -0.7) && !trace.startsolid)
		{
			ent->groundentity = NULL;
			return;
		}
	}

	if (!trace.startsolid && !trace.allsolid)
	{
		VectorCopy(trace.endpos, ent->s.origin);
		ent->groundentity = trace.ent;
		ent->groundentity_linkcount = trace.ent->linkcount;
		ent->velocity[2] = 0;
	}
}

void
M_CatagorizePosition(edict_t *ent)
{
	vec3_t point;
	int cont;

	if (!ent)
	{
		return;
	}

	if (!ent->client)
	{
		M_MonsterCatPos(ent);
		return;
	}

	/* get waterlevel */
	point[0] = ent->s.origin[0];
	point[1] = ent->s.origin[1];
	point[2] = ent->s.origin[2] + ent->mins[2] + 1;
	cont = gi.pointcontents(point);

	if (!(cont & MASK_WATER))
	{
		ent->waterlevel = WATER_NONE;
		ent->watertype = 0;
		return;
	}

	ent->watertype = cont;
	ent->waterlevel = WATER_FEET;
	point[2] += 26;
	cont = gi.pointcontents(point);

	if (!(cont & MASK_WATER))
	{
		return;
	}

	ent->waterlevel = WATER_WAIST;
	point[2] += 22;
	cont = gi.pointcontents(point);

	if (cont & MASK_WATER)
	{
		ent->waterlevel = WATER_UNDER;
	}
}

void
M_WorldEffects(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->health > 0)
	{
		if (!(ent->flags & FL_SWIM))
		{
			if (ent->waterlevel < WATER_UNDER || (ent->monsterinfo.aiflags & AI_SWIM_OK))
			{
				ent->air_finished = level.time + M_HOLD_BREATH_TIME;
			}
			else if (ent->air_finished < level.time && !(ent->flags & FL_AMPHIBIAN))
			{
				/* drown! */
				if (ent->pain_debounce_time < level.time)
				{
					int dmg;

					dmg = 2 + 2 * floor(level.time - ent->air_finished);

					if (dmg > 15)
					{
						dmg = 15;
					}

					T_Damage(ent, world, world, vec3_origin, ent->s.origin,
							vec3_origin, dmg, 0, DAMAGE_SUFFOCATION,MOD_WATER);
					ent->pain_debounce_time = level.time + 1;
				}
			}
		}
		else
		{
			if (ent->waterlevel > WATER_NONE || (ent->monsterinfo.aiflags & AI_SWIM_OK))
			{
				ent->air_finished = level.time + 9;
			}
			else if (ent->air_finished < level.time && !(ent->flags & FL_AMPHIBIAN))
			{
				/* suffocate! */
				if (ent->pain_debounce_time < level.time)
				{
					int dmg;

					dmg = 2 + 2 * floor(level.time - ent->air_finished);

					if (dmg > 15)
					{
						dmg = 15;
					}

					T_Damage(ent, world, world, vec3_origin, ent->s.origin,
							vec3_origin, dmg, 0, DAMAGE_SUFFOCATION,MOD_WATER);
					ent->pain_debounce_time = level.time + 1;
				}
			}
		}
	}

	if (ent->waterlevel == WATER_NONE)
	{
		// INWATER is set whether in lava, slime or water.
		if (ent->flags & FL_INWATER)
		{
			if (ent->flags & FL_INLAVA)
			{
				gi.sound(ent, CHAN_BODY, gi.soundindex("player/inlava.wav"), 1, ATTN_NORM, 0);
				ent->flags &= ~FL_INLAVA;
			}
			else if (ent->flags & FL_INSLIME)
			{
				gi.sound(ent, CHAN_BODY, gi.soundindex("player/muckexit.wav"), 1, ATTN_NORM, 0);
				ent->flags &= ~FL_INSLIME;
			}
			else
			{
				gi.sound(ent, CHAN_BODY, gi.soundindex("player/Water Exit.wav"), 1, ATTN_NORM, 0);
			}

			ent->flags &= ~FL_INWATER;
		}

		return;
	}

	if ((ent->watertype & CONTENTS_LAVA) && !(ent->flags & FL_IMMUNE_LAVA))
	{
		if (ent->damage_debounce_time < level.time)
		{
			ent->damage_debounce_time = level.time + 0.2;
			T_Damage(ent, world, world, vec3_origin, ent->s.origin,
					vec3_origin, 10 * ent->waterlevel, 0, DAMAGE_LAVA,MOD_LAVA);
		}
	}

	if ((ent->watertype & CONTENTS_SLIME) && !(ent->flags & FL_IMMUNE_SLIME))
	{
		if (ent->damage_debounce_time < level.time)
		{
			ent->damage_debounce_time = level.time + 1;
			T_Damage(ent, world, world, vec3_origin, ent->s.origin,
					vec3_origin, 4 * ent->waterlevel, 0, DAMAGE_SLIME,MOD_SLIME);
		}
	}

	if (!(ent->flags & FL_INWATER))
	{
		if (ent->watertype & CONTENTS_LAVA)
		{
			gi.sound(ent, CHAN_BODY, gi.soundindex("player/inlava.wav"), 1, ATTN_NORM, 0);
			ent->flags |= FL_INLAVA;
		}
		else
			if (ent->watertype & CONTENTS_SLIME)
		{
			gi.sound(ent, CHAN_BODY, gi.soundindex("player/muckin.wav"), 1, ATTN_NORM, 0);
			ent->flags |= FL_INSLIME;
		}
		else
		{
			gi.sound(ent, CHAN_BODY, gi.soundindex("player/Water Enter.wav"), 1, ATTN_NORM, 0);
		}

		// INWATER is set whether in lava, slime or water.
		ent->flags |= FL_INWATER;
		ent->damage_debounce_time = 0;
	}
}

void
M_droptofloor(edict_t *ent)
{
	vec3_t end;
	trace_t trace;

	if (!ent)
	{
		return;
	}

	if (Vec3IsZero(ent->mins) && Vec3IsZero(ent->maxs))
	{
		gi.dprintf("ERROR : %s at %s called drop to floor before having size set\n",
			ent->classname, vtos(ent->s.origin));
		if (ent->think == M_droptofloor)
			ent->think = NULL;//don't try again
		return;
	}

	ent->nextthink = level.time + FRAMETIME;

	ent->s.origin[2] += 1.0;
	VectorCopy(ent->s.origin, end);
	end[2] -= 256;

	trace = gi.trace(ent->s.origin, ent->mins, ent->maxs, end, ent, MASK_MONSTERSOLID);

	if (trace.allsolid || trace.startsolid)
	{
		gi.dprintf("ERROR : Object (%s) at %s started in solid\n", ent->classname, vtos(ent->s.origin));
		if (ent->think == M_droptofloor)
		{
			ent->think = NULL;//don't try again
			gi.linkentity(ent);
			M_CatagorizePosition (ent);
		}
		return;
	}

	if ((trace.fraction == 1) || trace.allsolid)
	{
		return;
	}

	VectorCopy(trace.endpos, ent->s.origin);

	gi.linkentity(ent);
	M_CheckGround(ent);
	M_CatagorizePosition(ent);

	// No need to think anymore if on the ground
	ent->think = NULL;
}

void
M_SetEffects(edict_t *ent)
{
	int remaining;

	if (!ent)
	{
		return;
	}

	ent->s.effects &= ~(EF_COLOR_SHELL | EF_POWERSCREEN | EF_DOUBLE | EF_QUAD | EF_PENT);
	ent->s.renderfx &= ~(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE);

	if (ent->monsterinfo.aiflags & AI_RESURRECTING)
	{
		ent->s.effects |= EF_COLOR_SHELL;
		ent->s.renderfx |= RF_SHELL_RED;
	}

	if (ent->health <= 0)
	{
		return;
	}

	if (ent->powerarmor_time > level.time)
	{
		if (ent->monsterinfo.power_armor_type == POWER_ARMOR_SCREEN)
		{
			ent->s.effects |= EF_POWERSCREEN;
		}
		else if (ent->monsterinfo.power_armor_type == POWER_ARMOR_SHIELD)
		{
			ent->s.effects |= EF_COLOR_SHELL;
			ent->s.renderfx |= RF_SHELL_GREEN;
		}
	}

	if (ent->monsterinfo.quad_framenum > level.framenum)
	{
		remaining = ent->monsterinfo.quad_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->s.effects |= EF_QUAD;
		}
	}
	else
	{
		ent->s.effects &= ~EF_QUAD;
	}

	if (ent->monsterinfo.double_framenum > level.framenum)
	{
		remaining = ent->monsterinfo.double_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->s.effects |= EF_DOUBLE;
		}
	}
	else
	{
		ent->s.effects &= ~EF_DOUBLE;
	}

	if (ent->monsterinfo.invincible_framenum > level.framenum)
	{
		remaining = ent->monsterinfo.invincible_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->s.effects |= EF_PENT;
		}
	}
	else
	{
		ent->s.effects &= ~EF_PENT;
	}
}

static int
M_GetModelIndex(edict_t *self)
{
	int modelindex;

	modelindex = self->s.modelindex;

	if (modelindex == CUSTOM_PLAYER_MODEL)
	{
		if (self->client)
		{
			char skinname[MAX_QPATH], modelname[MAX_QPATH];
			char *s;

			/* get selected player model from skin */
			Q_strlcpy(skinname, Info_ValueForKey(
				self->client->pers.userinfo, "skin"), sizeof(skinname));

			s = skinname;

			while(*s)
			{
				if (*s == '/')
				{
					*s = 0;
					break;
				}
				s++;
			}

			Com_sprintf(modelname, sizeof(modelname), "players/%s/tris.md2",
				skinname);
			modelindex = gi.modelindex(modelname);
		}
		else
		{
			modelindex = gi.modelindex("players/male/tris.md2");
		}
	}

	return modelindex;
}

static qboolean
M_SetAnimGroupFrameValuesInt(edict_t *self, const char *name,
	int *ofs_frames, int *num_frames, int select)
{
	const dmdxframegroup_t * frames;
	int num, i, modelindex, skipcount;

	skipcount = 0;
	modelindex = M_GetModelIndex(self);
	frames = gi.GetModelInfo(modelindex, &num, NULL, NULL);
	if (select)
	{
		int count = 0;

		for (i = 0; i < num; i++)
		{
			if (!strcmp(frames[i].name, name))
			{
				count++;
			}
		}

		if (count > 1)
		{
			/* use random if select is negative */
			if (select < 0)
			{
				skipcount = randk() % count;
			}
			/* use exact group if positive */
			else
			{
				skipcount = select % count;
			}
		}
	}

	for (i = 0; i < num; i++)
	{
		if (!strcmp(frames[i].name, name))
		{
			if (skipcount)
			{
				skipcount--;
				continue;
			}

			*ofs_frames = frames[i].ofs;
			*num_frames = frames[i].num;
			return true;
		}
	}

	return false;
}

void
M_SetStandMinMax(edict_t *ent, float *mins, float *maxs)
{
	const dmdxframegroup_t * frames;
	int num, i, modelindex;

	modelindex = M_GetModelIndex(ent);
	frames = gi.GetModelInfo(modelindex, &num, NULL, NULL);
	if (!frames || !num)
	{
		return;
	}

	for (i = 0; i < num; i++)
	{
		if (!strcmp(frames[i].name, "stand") ||
			!strcmp(frames[i].name, "idle"))
		{
			/* supposed that model has only single stand/idle */
			VectorCopy(frames[i].mins, mins);
			VectorCopy(frames[i].maxs, maxs);
			return;
		}
	}
}

/* Use multy to select random group from same names */
void
M_SetAnimGroupFrameValues(edict_t *self, const char *name,
	int *ofs_frames, int *num_frames, int select)
{
	if (M_SetAnimGroupFrameValuesInt(self, name, ofs_frames, num_frames, select))
	{
		return;
	}

	if (!strcmp(name, "stand"))
	{
		/* no stand animations */
		M_SetAnimGroupFrameValuesInt(self, "idle", ofs_frames, num_frames, select);
	}
	else if (!strcmp(name, "crstnd"))
	{
		/* no crstnd animations */
		if (M_SetAnimGroupFrameValuesInt(self, "crwalk", ofs_frames, num_frames, select))
		{
			if (*num_frames > 1)
			{
				*num_frames = 1;
			}
		}
	}
	else if (!strcmp(name, "crpain"))
	{
		/* no crpain animations */
		M_SetAnimGroupFrameValuesInt(self, "pain", ofs_frames, num_frames, select);
	}
	else if (!strcmp(name, "flipoff"))
	{
		/* no flipoff animations */
		M_SetAnimGroupFrameValuesInt(self, "flip", ofs_frames, num_frames, select);
	}
	else if (!strcmp(name, "dodge"))
	{
		/* no dodge animations */
		M_SetAnimGroupFrameValuesInt(self, "duck", ofs_frames, num_frames, select);
	}
	else if (!strcmp(name, "swim") ||
			!strcmp(name, "runs") ||
			!strcmp(name, "jump"))
	{
		if (!M_SetAnimGroupFrameValuesInt(self, "run", ofs_frames, num_frames, select))
		{
			/* no swim / jump -> run -> walk animations */
			M_SetAnimGroupFrameValuesInt(self, "walk", ofs_frames, num_frames, select);
		}
	}
	else if (!strcmp(name, "run") ||
			!strcmp(name, "fly"))
	{
		/* no run, fly, swim animations */
		M_SetAnimGroupFrameValuesInt(self, "walk", ofs_frames, num_frames, select);
	}
}

static void
M_FixStuckMonster(edict_t *self)
{
	trace_t tr;

	tr = gi.trace(self->s.origin, self->mins, self->maxs, self->s.origin, self, MASK_SOLID);
	if (!tr.startsolid)
	{
		return;
	}

	FixEntityPosition(self->mins, self->maxs, self, self->s.origin, MASK_SOLID);

	tr = gi.trace(self->s.origin, self->mins, self->maxs, self->s.origin, self, MASK_SOLID);

	if (tr.startsolid)
	{
		gi.dprintf("%s: %s stuck in solid at %s with scale %.2f\n",
				__func__,
				self->classname,
				vtos(self->s.origin),
				(self->rrs.scale[0] + self->rrs.scale[1] + self->rrs.scale[2]) / 3.0);
	}
}

void
M_SetAnimGroupFrame(edict_t *self, const char *name, qboolean fixpos)
{
	int i, ofs_frames = 0, num_frames = 1;

	if (!self || !name)
	{
		return;
	}

	M_SetAnimGroupFrameValues(self, name, &ofs_frames, &num_frames, 0);

	i = self->s.frame - ofs_frames;

	if (i < 0)
	{
		i = 0;
	}
	i++;

	self->s.frame = ofs_frames + i % num_frames;

	if (fixpos)
	{
		gi.GetModelFrameInfo(self->s.modelindex, self->s.frame,
			self->mins, self->maxs);
		M_FixStuckMonster(self);
	}
}

static void
M_SetAnimGroupMMoveInt(edict_t *self, mmove_t *mmove, const char *name, int select)
{
	int ofs_frames, num_frames, base_numframe;

	if (mmove->firstframe < mmove->lastframe)
	{
		ofs_frames = mmove->firstframe;
		num_frames = mmove->lastframe - mmove->firstframe + 1;
	}
	else
	{
		ofs_frames = mmove->lastframe;
		num_frames = mmove->firstframe - mmove->lastframe + 1;
	}

	base_numframe = num_frames;

	M_SetAnimGroupFrameValues(self, name, &ofs_frames, &num_frames, select);

	num_frames = Q_min(num_frames, base_numframe);

	if (mmove->firstframe < mmove->lastframe)
	{
		mmove->firstframe = ofs_frames;
		mmove->lastframe = ofs_frames + num_frames - 1;
	}
	else
	{
		mmove->lastframe = ofs_frames;
		mmove->firstframe = ofs_frames + num_frames - 1;
	}
}

void
M_SetAnimGroupMMove(edict_t *self, mmove_t *mmove, const mmove_t *mmove_base,
	const char *name, int select)
{
	if (mmove->firstframe || mmove->lastframe)
	{
		return;
	}

	memcpy(mmove, mmove_base, sizeof(mmove_t));

	M_SetAnimGroupMMoveInt(self, mmove, name, select);
}

void
M_SetAnimGroupMMoveOffset(edict_t *self, mmove_t *mmove, const mmove_t *mmove_base,
	const char *name, int select, int offset)
{
	int numframes;

	/* mmove started not from begin and has limited frames*/
	if (mmove->firstframe || mmove->lastframe)
	{
		return;
	}

	numframes = mmove_base->lastframe - mmove_base->firstframe;
	memcpy(mmove, mmove_base, sizeof(mmove_t));
	mmove->firstframe -= offset;

	M_SetAnimGroupMMoveInt(self, mmove, name, select);

	mmove->firstframe += offset;
	mmove->lastframe = Q_min(mmove->lastframe, mmove->firstframe + numframes);
}

/* ------------------------------------------------------------------------------
	M_MoveFrame - unless a nextframe is specified, advance to the next frame listed in
	the Animation Frame Array.   Execute any aifunction or think function specified
	with the given frame.
 --------------------------------------------------------------------------------*/
extern qboolean MonsterAdvanceFrame;

void
M_MoveFrame(edict_t *self)
{
	int index, firstframe, lastframe;
	qboolean reverse = false;
	mmove_t *move;

	if (!self)
	{
		return;
	}

	move = self->monsterinfo.currentmove;
	if (move)
	{
		firstframe = move->firstframe;
		lastframe = move->lastframe;

		if (lastframe < firstframe)
		{
			reverse = true;
			firstframe = move->lastframe;
			lastframe = move->firstframe;
		}
	}
	else if (self->monsterinfo.action)
	{
		firstframe = self->monsterinfo.firstframe;

		if (self->monsterinfo.numframes > 0)
		{
			lastframe = firstframe + self->monsterinfo.numframes - 1;
		}
		else
		{
			lastframe = firstframe - self->monsterinfo.numframes - 1;
		}
	}
	else
	{
		/* if move is NULL, then this monster needs to have an anim set on it or all is lost. */
		gi.dprintf("MONSTER: '%s', at %s has no move pointer.  Setting to move zero.\n", self->classname, self->s.origin);
		self->think = NULL;
		self->nextthink = -1;
		return;
	}

	if (move && move->h2frames)
	{
		self->nextthink = level.time + self->monsterinfo.thinkinc;

		//There is a voice sound waiting to play
		if (self->monsterinfo.sound_pending && self->monsterinfo.sound_start <= level.time)
		{
			//Post a message and make the monster speak
			G_QPostMessage(self, MSG_VOICE_PUPPET, PRI_DIRECTIVE, MSG_VOICE_PUPPET_FORMAT, self->monsterinfo.sound_pending);

			//Sound queue is free
			self->monsterinfo.sound_pending = 0;
		}

		// If this is set, the monster runs absolutely no animations or ai
		if (sv_freezemonsters->value != 0 && !MonsterAdvanceFrame)
			return;

		// Forcing the next frame index - usually the start of an animation
		if (self->monsterinfo.nextframeindex > -1)
		{
			self->monsterinfo.currframeindex = self->monsterinfo.nextframeindex;
			self->monsterinfo.nextframeindex = -1;
		}
		else
		{
			if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
			{
				++self->monsterinfo.currframeindex;
				{
					int numframes = move->lastframe - move->firstframe + 1;
					if (self->monsterinfo.currframeindex >= numframes)
						self->monsterinfo.currframeindex = 0;
				}
			}

			if (self->monsterinfo.currframeindex == ( (move->lastframe - move->firstframe + 1) - 1))
			{
				if (move->endfunc)
				{
					move->endfunc(self);

					/* regrab move, endfunc is very likely to change it */
					move = self->monsterinfo.currentmove;

					/* check for death */
					if (self->svflags & SVF_DEADMONSTER)
					{
						return;
					}
				}
			}
		}

		index = self->monsterinfo.currframeindex;
		self->s.frame = move->h2frames[index].framenum;

		//this is consistent with the mmove_t in the monster anims.
		//currently all of the *real* movement happens in the
		//"actionfunc" instead of the move func
		if (!(self->monsterinfo.aiflags & AI_DONT_THINK))
		{
			if (move->h2frames[index].movefunc)
			{
				move->h2frames[index].movefunc(self,
					move->h2frames[index].var1,
					move->h2frames[index].var2,
					move->h2frames[index].var3);
			}

			if (move->h2frames[index].actionfunc)
			{
				if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
				{//Put scaling into SV_Movestep since this isn't ALWAYS the movement function
					move->h2frames[index].actionfunc(self, move->h2frames[index].var4);//* self->monsterinfo.scale);
				}
				else
				{
					move->h2frames[index].actionfunc (self, 0);
				}
			}

			if (move->h2frames[index].thinkfunc)
			{
				move->h2frames[index].thinkfunc(self);
			}
		}

		return;
	}

	self->nextthink = level.time + FRAMETIME;

	if ((self->monsterinfo.nextframe) &&
		(self->monsterinfo.nextframe >= firstframe) &&
		(self->monsterinfo.nextframe <= lastframe))
	{
		if (self->s.frame != self->monsterinfo.nextframe)
		{
			self->s.frame = self->monsterinfo.nextframe;
			self->monsterinfo.aiflags &= ~AI_HOLD_FRAME;
		}

		self->monsterinfo.nextframe = 0;
	}
	else
	{
		/* prevent nextframe from leaking into a future move */
		self->monsterinfo.nextframe = 0;

		if (((self->s.frame == lastframe) && !reverse) ||
			((self->s.frame == firstframe) && reverse))
		{
			if (move && move->endfunc)
			{
				move->endfunc(self);

				/* regrab move, endfunc is very likely to change it */
				move = self->monsterinfo.currentmove;

				/* we need to recompute as endfunc may have swapped to a move with a different frame range */
				if (move)
				{
					firstframe = move->firstframe;
					lastframe = move->lastframe;

					reverse = false;

					if (lastframe < firstframe)
					{
						reverse = true;
						firstframe = move->lastframe;
						lastframe = move->firstframe;
					}
				}

				/* check for death */
				if (self->svflags & SVF_DEADMONSTER)
				{
					return;
				}
			}
			else if (self->monsterinfo.action &&
				self->monsterinfo.run &&
				(!strcmp(self->monsterinfo.action, "attack") ||
				 !strcmp(self->monsterinfo.action, "activate") ||
				 !strcmp(self->monsterinfo.action, "pain") ||
				 !strcmp(self->monsterinfo.action, "dodge") ||
				 !strcmp(self->monsterinfo.action, "melee")))
			{
				/* last frame in pain / attack go to run action */
				self->monsterinfo.run(self);
			}
			else if (self->monsterinfo.action &&
				self->monsterinfo.idle &&
				(!strcmp(self->monsterinfo.action, "deactivate")))
			{
				/* last frame in deactivate go to idle action */
				self->monsterinfo.idle(self);
			}
			else if (self->monsterinfo.action &&
				!strcmp(self->monsterinfo.action, "death"))
			{
				/* last frame in pain go to death action */
				monster_dynamic_dead(self);
			}
		}

		if ((self->s.frame < firstframe) ||
			(self->s.frame > lastframe))
		{
			self->monsterinfo.aiflags &= ~AI_HOLD_FRAME;
			self->s.frame = firstframe;
		}
		else
		{
			if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
			{
				if (!reverse)
				{
					self->s.frame++;

					if (self->s.frame > lastframe)
					{
						self->s.frame = firstframe;
					}
				}
				else
				{
					self->s.frame--;

					if (self->s.frame < firstframe)
					{
						self->s.frame = lastframe;
					}
				}
			}
		}
	}

	index = self->s.frame - firstframe;

	if (move && move->frame[index].aifunc)
	{
		if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
		{
			move->frame[index].aifunc(self,
					move->frame[index].dist * self->monsterinfo.scale);
		}
		else
		{
			move->frame[index].aifunc(self, 0);
		}
	}
	else if (self->monsterinfo.action)
	{
		if (!strcmp(self->monsterinfo.action, "run") ||
			!strcmp(self->monsterinfo.action, "runs") ||
			!strcmp(self->monsterinfo.action, "swim") ||
			!strcmp(self->monsterinfo.action, "fly"))
		{
			if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
			{
				ai_run(self,
					self->monsterinfo.run_dist * self->monsterinfo.scale);
			}
			else
			{
				ai_run(self, 0);
			}
		}
		else if (!strcmp(self->monsterinfo.action, "walk"))
		{
			if (!(self->monsterinfo.aiflags & AI_HOLD_FRAME))
			{
				ai_walk(self,
					self->monsterinfo.walk_dist * self->monsterinfo.scale);
			}
			else
			{
				ai_walk(self, 0);
			}
		}
		else if (!strcmp(self->monsterinfo.action, "stand") ||
			!strcmp(self->monsterinfo.action, "hover") ||
			!strcmp(self->monsterinfo.action, "standidle") ||
			!strcmp(self->monsterinfo.action, "idle"))
		{
			ai_stand(self, 0);
		}
		else if (!strcmp(self->monsterinfo.action, "pain") ||
			!strcmp(self->monsterinfo.action, "activate") ||
			!strcmp(self->monsterinfo.action, "deactivate") ||
			!strcmp(self->monsterinfo.action, "death") ||
			!strcmp(self->monsterinfo.action, "dodge"))
		{
			ai_move(self, 0);
		}
		else if (!strcmp(self->monsterinfo.action, "attack") ||
			!strcmp(self->monsterinfo.action, "melee"))
		{
			ai_charge(self, 0);
		}
	}

	if (move)
	{
		if (move->frame[index].thinkfunc)
		{
			move->frame[index].thinkfunc(self);
		}
	}
	else
	{
		int middle;

		middle = (lastframe - firstframe) / 2;

		if ((middle == index) && (
			!strcmp(self->monsterinfo.action, "attack") ||
			!strcmp(self->monsterinfo.action, "melee")
		))
		{
			monster_dynamic_damage(self);
		}
	}
}

void
monster_dynamic_damage(edict_t *self)
{
	vec3_t dir;
	int damage;


	if (!self->enemy || ((self->dmg <= 0) && (self->dmg_range <= 0)))
	{
		return;
	}

	VectorSubtract(self->s.origin, self->enemy->s.origin, dir);

	if (VectorLength(dir) > 100.0)
	{
		return;
	}

	damage = self->dmg + random() * self->dmg_range;

	fire_hit(self, self->damage_aim, damage, damage);
}

static void
monster_dynamic_setframes(edict_t *self, int select)
{
	qboolean reverse = false;

	if (!self || !self->monsterinfo.action)
	{
		return;
	}

	if (self->monsterinfo.numframes < 0)
	{
		self->monsterinfo.numframes *= -1;
		reverse = true;
	}

	M_SetAnimGroupFrameValues(self, self->monsterinfo.action,
		&self->monsterinfo.firstframe, &self->monsterinfo.numframes, select);

	if (reverse)
	{
		self->monsterinfo.numframes *= -1;
	}
}

void
monster_dynamic_action(edict_t *self, const char *action, int select)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.currentmove = NULL;
	self->monsterinfo.action = action;
	monster_dynamic_setframes(self, select);
}

void
monster_dynamic_walk(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->flags & FL_FLY)
	{
		monster_dynamic_action(self, "fly", 0);
	}
	else if (self->flags & FL_SWIM)
	{
		monster_dynamic_action(self, "swim", 0);
	}
	else
	{
		monster_dynamic_action(self, "walk", 0);
	}
}

void
monster_dynamic_run(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->flags & FL_FLY)
	{
		monster_dynamic_action(self, "fly", 0);
	}
	else if (self->flags & FL_SWIM)
	{
		monster_dynamic_action(self, "swim", 0);
	}
	else
	{
		monster_dynamic_action(self, "run", 0);
	}
}

void
monster_dynamic_idle(edict_t *self)
{
	monster_dynamic_action(self, "idle", -1);
}

void
monster_dynamic_attack(edict_t *self)
{
	monster_dynamic_action(self, "attack", -1);
}

/*--------------------------------------
 It is assumed all bounding boxes for objects were initially implimented as if the objects
 yaw was 0
----------------------------------------*/
void
monster_sync_scale_mins_maxs(edict_t *self)
{
	vec3_t holdmins,holdmaxs;
	vec3_t forward, right;
	vec3_t point[4],minpoint,maxpoint;
	int i;

	VectorCopy(self->mins, holdmins);
	VectorCopy(self->maxs, holdmaxs);

	AngleVectors(self->s.angles, forward, right,NULL);

	VectorMA(self->s.origin, holdmins[0], forward, point[0]);
	VectorMA(point[0], holdmins[1],right, point[0]);

	VectorMA(self->s.origin, holdmaxs[0], forward, point[1]);
	VectorMA(point[1], holdmaxs[1],right, point[1]);

	VectorMA(self->s.origin, holdmins[0], forward, point[2]);
	VectorMA(point[2], holdmaxs[1],right, point[2]);

	VectorMA(self->s.origin, holdmaxs[0], forward, point[3]);
	VectorMA(point[3], holdmins[1],right, point[3]);

	minpoint[0] = point[0][0];
	minpoint[1] = point[0][1];

	maxpoint[0] = point[0][0];
	maxpoint[1] = point[0][1];

	// Find max and min point
	for (i = 0; i < 4;++i)
	{
		if (point[i][0] < minpoint[0])
			minpoint[0] = point[i][0];

		if (point[i][1] < minpoint[1])
			minpoint[1] = point[i][1];


		if (point[i][0] > maxpoint[0])
			maxpoint[0] = point[i][0];

		if (point[i][1] > maxpoint[1])
			maxpoint[1] = point[i][1];
	}

	self->mins[0] = (minpoint[0] - self->s.origin[0]) * self->rrs.scale[0];
	self->mins[1] = (minpoint[1] - self->s.origin[1]) * self->rrs.scale[1];
	self->mins[2] *= self->rrs.scale[2];

	self->maxs[0] = (maxpoint[0] - self->s.origin[0]) * self->rrs.scale[0];
	self->maxs[1] = (maxpoint[1] - self->s.origin[1]) * self->rrs.scale[1];
	self->maxs[2] *= self->rrs.scale[2];
}

void
monster_dynamic_dead(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_TOSS;
	self->svflags |= SVF_DEADMONSTER;
	self->nextthink = 0;
	gi.linkentity(self);
}

void
monster_dynamic_die_noanim(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point)
{
	monster_dynamic_dead(self);
}

void
monster_dynamic_die(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point)
{
	if (!self)
	{
		return;
	}

	if (self->health <= self->gib_health)
	{
		gi.sound(self, CHAN_VOICE, gi.soundindex("misc/udeath.wav"), 1, ATTN_NORM, 0);
		ThrowGib(self, NULL, damage, self->gib);
		ThrowHead(self, NULL, damage, self->gib);
		self->deadflag = DEAD_DEAD;
		return;
	}

	if (self->deadflag == DEAD_DEAD)
	{
		return;
	}

	self->deadflag = DEAD_DEAD;
	self->takedamage = DAMAGE_YES;

	monster_dynamic_action(self, "death", -1);
}

void
monster_dynamic_melee(edict_t *self)
{
	monster_dynamic_action(self, "melee", 0);
}

void
monster_dynamic_dodge(edict_t *self, edict_t *attacker, float eta,
	trace_t *trace /* unused */)
{
	if (!self || !attacker)
	{
		return;
	}

	if (random() > 0.25)
	{
		return;
	}

	if (!self->enemy)
	{
		self->enemy = attacker;
		FoundTarget(self, true);
	}

	monster_dynamic_action(self, "dodge", 0);
}

void
monster_dynamic_pain_noanim(edict_t *self, edict_t *other /* unused */,
		float kick /* unused */, int damage)
{
}

void
monster_dynamic_pain(edict_t *self, edict_t *other /* unused */,
		float kick /* unused */, int damage)
{
	if (!self)
	{
		return;
	}

	if (skill->value == SKILL_HARDPLUS)
	{
		return; /* no pain anims in nightmare */
	}

	monster_dynamic_action(self, "pain", -1);
}

void
monster_dynamic_stand(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->flags & FL_FLY)
	{
		monster_dynamic_action(self, "hover", 0);
	}
	else if (self->flags & FL_SWIM)
	{
		monster_dynamic_action(self, "swim", 0);
	}
	else
	{
		monster_dynamic_action(self, "stand", 0);
	}
}

void
monster_dynamic_search(edict_t *self)
{
}

void
monster_dynamic_sight(edict_t *self, edict_t *other /* unused */)
{
}

void
monster_dynamic_setinfo(edict_t *self)
{
	const dmdxframegroup_t * frames;
	int num;

	if (!self)
	{
		return;
	}

	self->monsterinfo.walk = monster_dynamic_walk;
	self->monsterinfo.run = monster_dynamic_run;
	self->monsterinfo.stand = monster_dynamic_stand;
	self->monsterinfo.search = monster_dynamic_search;
	self->monsterinfo.sight = monster_dynamic_sight;
	self->monsterinfo.attack = monster_dynamic_attack;
	self->pain = monster_dynamic_pain_noanim;
	self->die = monster_dynamic_die_noanim;

	/* Check frame names for optional move animation */
	frames = gi.GetModelInfo(self->s.modelindex, &num, NULL, NULL);
	if (frames && num)
	{
		size_t i;

		for (i = 0; i < num; i++)
		{
			if (!strcmp(frames[i].name, "idle"))
			{
				self->monsterinfo.idle = monster_dynamic_idle;
			}
			else if (!strcmp(frames[i].name, "pain"))
			{
				self->pain = monster_dynamic_pain;
			}
			else if (!strcmp(frames[i].name, "attack"))
			{
				self->monsterinfo.attack = monster_dynamic_attack;
			}
			else if (!strcmp(frames[i].name, "death"))
			{
				self->die = monster_dynamic_die;
			}
			else if (!strcmp(frames[i].name, "dodge") ||
				!strcmp(frames[i].name, "duck"))
			{
				self->monsterinfo.dodge = monster_dynamic_dodge;
			}
			else if (!strcmp(frames[i].name, "melee"))
			{
				self->monsterinfo.melee = monster_dynamic_melee;
			}
		}
	}
}

void
object_think(edict_t *self)
{
	M_SetAnimGroupFrame(self, self->monsterinfo.action, false);
	self->nextthink = level.time + FRAMETIME;
}

static const char *object_actions[] = {
	"banner",
	"flagg",
	"flame",
	"poly",
};

void
object_spawn(edict_t *self)
{
	const dmdxframegroup_t * frames;
	int i, num;

	if (!self)
	{
		return;
	}

	/* Check frame names for optional move animation */
	frames = gi.GetModelInfo(self->s.modelindex, &num, NULL, NULL);
	if (!frames || num != 1)
	{
		gi.dprintf("no known frame groups in %s\n", self->classname);
		return;
	}

	/* need to use static strings */
	for (i = 0; i < ARRLEN(object_actions); i ++)
	{
		if (!strcmp(frames[0].name, object_actions[i]))
		{
			self->monsterinfo.action = object_actions[i];
		}
	}

	if (!self->monsterinfo.action)
	{
		gi.dprintf("no known action in %s\n", self->classname);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->nextthink = level.time + FRAMETIME;
	self->think = object_think;
	gi.linkentity(self);
}

static void
M_ProcessPain(edict_t *self)
{
	if (self->healthtarget)
	{
		const char *target = self->target;
		self->target = self->healthtarget;
		G_UseTargets(self, self->enemy);
		self->target = target;
	}
}

void
monster_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	M_ProcessPain(self);

	M_MoveFrame(self);

	if (self->linkcount != self->monsterinfo.linkcount)
	{
		self->monsterinfo.linkcount = self->linkcount;
		M_CheckGround(self);
	}

	M_CatagorizePosition(self);
	M_WorldEffects(self);
}

/*
 * Using a monster makes it angry
 * at the current activator
 */
void
monster_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	if (self->enemy)
	{
		return;
	}

	if (self->health <= 0)
	{
		return;
	}

	if (activator->flags & FL_NOTARGET)
	{
		return;
	}

	if (!(activator->client) && !(activator->monsterinfo.aiflags & AI_GOOD_GUY))
	{
		return;
	}

	if (activator->flags & FL_DISGUISED)
	{
		return;
	}

	/* delay reaction so if the monster is
	   teleported, its sound is still heard */
	self->enemy = activator;
	FoundTarget(self, true);
}


void monster_start_go (edict_t *self);

void
monster_triggered_spawn(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.origin[2] += 1;
	KillBox(self);

	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_STEP;
	self->svflags &= ~SVF_NOCLIENT;
	self->air_finished = level.time + M_HOLD_BREATH_TIME;
	gi.linkentity(self);

	monster_start_go(self);

	if (strcmp(self->classname, "monster_fixbot") == 0)
	{
		if (self->spawnflags & (SPAWNFLAG_FIXBOT_LANDING | SPAWNFLAG_FIXBOT_TAKEOFF | SPAWNFLAG_FIXBOT_FIXIT))
		{
			self->enemy = NULL;
			return;
		}
	}

	if ((self->classID == CID_ASSASSIN) && (self->spawnflags & MSF_ASS_TPORTAMBUSH))
	{
		vec3_t	pos;

		FoundTarget (self, true);
		VectorCopy(self->s.origin, pos);
		pos[2]+=self->mins[2];
		gi.CreateEffect(NULL, FX_TPORTSMOKE, 0, pos, "");
	}
	else if (self->enemy && !(self->spawnflags & SPAWNFLAG_MONSTER_AMBUSH) &&
		!(self->enemy->flags & FL_NOTARGET))
	{
		if (!(self->enemy->flags & FL_DISGUISED))
		{
			FoundTarget(self, true);
		}
		else
		{
			self->enemy = NULL;
		}
	}
	else
	{
		self->enemy = NULL;
	}
}

void
monster_triggered_spawn_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	/* we have a one frame delay here so we
	   don't telefrag the guy who activated us */
	self->spawnflags &= ~SPAWNFLAG_MONSTER_TRIGGER_SPAWN;
	self->think = monster_triggered_spawn;
	self->nextthink = level.time + FRAMETIME;

	if (activator->client)
	{
		self->enemy = activator;
	}

	self->use = monster_use;

	if (self->spawnflags & SPAWNFLAG_MONSTER_SCENIC)
	{
		int i;

		M_droptofloor(self);

		self->nextthink = 0;
		self->think(self);

		if (self->spawnflags & SPAWNFLAG_MONSTER_AMBUSH)
		{
			monster_use(self, other, activator);
		}

		for (i = 0; i < 30; i++)
		{
			self->think(self);
		}
	}
}

static void
monster_triggered_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT;
	self->nextthink = 0;
	self->use = monster_triggered_spawn_use;
}

/*
 * When a monster dies, it fires all of its targets
 * with the current enemy as activator.
 */
void
monster_death_use(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->flags &= ~(FL_FLY | FL_SWIM);

	if (self->item)
	{
		Drop_Item(self, self->item);
		self->item = NULL;
	}

	if (self->deathtarget)
	{
		self->target = self->deathtarget;
	}

	if (self->target)
	{
		G_UseTargets(self, self->enemy);
	}

	if (self->healthtarget)
	{
		self->target = self->healthtarget;
		G_UseTargets(self, self->enemy);
	}
}

/* ================================================================== */

static void
MG_CheckInGround(edict_t *self)
{
	if (gi.pointcontents(self->s.origin)&CONTENTS_SOLID)
	{
		gi.dprintf("%s's origin at %s in solid!!!\n", self->classname, vtos(self->s.origin));
	}
	else
	{//check down against world- does not check against entities! Does not check up against cieling (why would they put one close to a cieling???)
		vec3_t		top, bottom, mins, maxs;
		trace_t		trace;

		VectorCopy(self->s.origin, top);
		VectorCopy(self->s.origin, bottom);
		top[2] += self->maxs[2] - 1;
		bottom[2] += self->mins[2];

		VectorSet(mins, self->mins[0], self->mins[1], 0);
		VectorSet(maxs, self->maxs[0], self->maxs[1], 1);

		trace = gi.trace(top, mins, maxs, bottom, self, MASK_SOLID);
		if (trace.allsolid || trace.startsolid)//monster in solid, can't be fixed
		{
			gi.dprintf("top of %s at %s in solid architecture(%s)!!!\n", self->classname, vtos(self->s.origin), trace.ent->classname);
		}
		else if (trace.fraction < 1.0f)
		{//buoy is in the ground
			VectorCopy(trace.endpos, bottom);
			bottom[2] -= self->mins[2];
			if ((int)(trace.endpos[2]) != (int)(self->s.origin[2]))
				gi.dprintf("%s at %s was in ground(%s), moved to %s...!!!\n", self->classname, vtos(self->s.origin), trace.ent->classname, vtos(bottom));
			VectorCopy(bottom, self->s.origin);
		}
		//fixme- check against other ents too? same trace or second one?
	}
}

static float
monster_get_scale(edict_t *self)
{
	float scale;
	int i;

	scale = 0.0;

	for (i = 0; i < 3; i++)
	{
		if (!self->rrs.scale[i])
		{
			/* fix empty scale */
			self->rrs.scale[i] = 1.0f;
		}

		scale += self->rrs.scale[i];
	}

	scale /= 3.0;

	return scale;
}

qboolean
monster_start(edict_t *self)
{
	float scale;

	if (!self)
	{
		return false;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return false;
	}

	if ((self->spawnflags & SPAWNFLAG_MONSTER_FUBAR) && !(self->monsterinfo.aiflags & AI_GOOD_GUY))
	{
		self->spawnflags &= ~SPAWNFLAG_MONSTER_FUBAR;
		self->spawnflags |= SPAWNFLAG_MONSTER_AMBUSH;
	}

	if ((self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN) && !self->targetname)
	{
		if (g_fix_triggered->value)
		{
			self->spawnflags &= ~SPAWNFLAG_MONSTER_TRIGGER_SPAWN;
		}

		gi.dprintf ("triggered %s at %s has no targetname\n", self->classname, vtos (self->s.origin));
	}

	if ((!(self->monsterinfo.aiflags & AI_GOOD_GUY)) &&
		!(self->spawnflags & SPAWNFLAG_MONSTER_DEAD) &&
		(!(self->monsterinfo.aiflags & AI_DO_NOT_COUNT)))
	{
		level.total_monsters++;
	}

	self->monsterinfo.awake = false;
	self->nextthink = level.time + FRAMETIME;
	self->svflags |= SVF_MONSTER;
	self->s.renderfx |= RF_FRAMELERP;
	self->takedamage = DAMAGE_AIM;
	self->air_finished = level.time + M_HOLD_BREATH_TIME;

	self->use = monster_use;
	self->touch = M_Touch;
	self->monsterinfo.alert = defaultMonsterAlerted;//I don't understand why I get a warning here...

	if (!self->max_health)
	{
		self->max_health = self->health;
	}

	self->clipmask = MASK_MONSTERSOLID;
	if (!self->gib)
	{
		self->gib = GIB_ORGANIC;
	}

	/* Stop the camera clipping with monsters, except the trial beast. */
	if (self->classID != CID_TBEAST)
	{
		self->s.effects|=EF_CAMERA_NO_CLIP;
	}

	self->s.skinnum = 0;
	self->deadflag = DEAD_NO;
	self->svflags &= ~SVF_DEADMONSTER;
	self->monsterinfo.thinkinc = MONSTER_THINK_INC;//FRAMETIME;
	self->monsterinfo.nextframeindex = -1;

	if (!self->monsterinfo.checkattack)
	{
		self->monsterinfo.checkattack = M_CheckAttack;
	}

	if (ai_model_scale->value > 0)
	{
		scale = ai_model_scale->value;
		VectorSet(self->rrs.scale, scale, scale, scale);
	}

	scale = monster_get_scale(self);

	/* non default scale */
	if (scale != 1.0)
	{
		self->monsterinfo.scale *= scale;
		self->mass *= scale;

		monster_sync_scale_mins_maxs(self);
	}

	VectorCopy(self->s.origin, self->s.old_origin);

	M_FixStuckMonster(self);

	if (st.item)
	{
		self->item = FindItemByClassname(st.item);

		if (!self->item)
		{
			gi.dprintf("%s at %s has bad item: %s\n", self->classname,
					vtos(self->s.origin), st.item);
		}
	}

	/* randomize what frame they start on */
	if (self->monsterinfo.currentmove)
	{
		self->s.frame = self->monsterinfo.currentmove->firstframe +
			(randk() % (self->monsterinfo.currentmove->lastframe -
					   self->monsterinfo.currentmove->firstframe + 1));
	}
	else if (self->monsterinfo.action)
	{
		int ofs_frames = 0, num_frames = 1;

		M_SetAnimGroupFrameValues(self, self->monsterinfo.action,
			&ofs_frames, &num_frames, 0);

		self->s.frame = ofs_frames + (randk() % num_frames);
	}

	if (!self->mass)
	{
		self->mass = 200;
	}

	self->oldenemy_debounce_time = -1;

	return true;
}

static void
MG_BBoxAndOriginAdjustForScale (edict_t *self)
{
	float	o_mins2;

	if (!self->rrs.scale[0] ||
		!self->rrs.scale[1] ||
		!self->rrs.scale[2])
	{
		if (!self->monsterinfo.scale)
		{
			self->monsterinfo.scale = 1.0f;
			VectorSet(self->rrs.scale,
				self->monsterinfo.scale,
				self->monsterinfo.scale,
				self->monsterinfo.scale);
		}
	}
	else if (!self->monsterinfo.scale)
	{
		self->monsterinfo.scale = AVG_VEC3T(self->rrs.scale);
	}

	o_mins2 = self->mins[2];

	Vec3ScaleAssign(AVG_VEC3T(self->rrs.scale), self->mins);
	Vec3ScaleAssign(AVG_VEC3T(self->rrs.scale), self->maxs);

	self->s.origin[2] += o_mins2 - self->mins[2];

	gi.linkentity(self);
}

void
monster_start_go(edict_t *self)
{
	vec3_t v;
	float	volume;
	qboolean spawn_dead;

	if (!self)
	{
		return;
	}

	if (self->health <= 0)
	{
		return;
	}

	MG_BBoxAndOriginAdjustForScale(self);
	MG_CheckInGround(self);

	if (!self->mass)
		self->mass = 100;

	if (AVG_VEC3T(self->rrs.scale))
	{
		self->mass *= AVG_VEC3T(self->rrs.scale);
	}

	if (self->spawnflags & MSF_COWARD)//start off running away- FIXME: let them specify a flee_time and use AI_FLEE if one is set?  Would anyone ever use this?!?!?
		self->monsterinfo.aiflags |= AI_COWARD;

	if (self->spawnflags&MSF_STALK)//stalks enemies- only approaches and attacks from behind
		self->ai_mood_flags |= AI_MOOD_FLAG_BACKSTAB;

	if (self->spawnflags&MSF_MELEE_LEAD)//lead enemies in melee and tries to cut them off
		self->ai_mood_flags |= AI_MOOD_FLAG_PREDICT;

	if (!self->wakeup_distance)
		self->wakeup_distance = MAX_SIGHT_PLAYER_DIST;

	volume = VectorLength(self->size);
	if (volume < 32)
		self->svflags |= SVF_DO_NO_IMPACT_DMG;

	self->jump_time = level.time + 2;//so they don't take damage from the fall after spawning...

	self->monsterinfo.coop_check_debounce_time = 0;
	self->monsterinfo.pausetime = -1;
	if (self->enemy)
	{
		/* spawned mad */
		FoundTarget(self, false);
		self->think = monster_think;
		self->nextthink = level.time + FRAMETIME;
		return;
	}

	/* check for target to combat_point and change to combattarget */
	if (self->target)
	{
		qboolean notcombat;
		qboolean fixup;
		edict_t *target;

		target = NULL;
		notcombat = false;
		fixup = false;

		while ((target = G_Find(target, FOFS(targetname), self->target)) != NULL)
		{
			if (strcmp(target->classname, "point_combat") == 0)
			{
				self->combattarget = self->target;
				fixup = true;
			}
			else
			{
				notcombat = true;
			}
		}

		if (notcombat && self->combattarget)
		{
			gi.dprintf("%s at %s has target with mixed types\n",
					self->classname, vtos(self->s.origin));
		}

		if (fixup)
		{
			self->target = NULL;
		}
	}

	/* validate combattarget */
	if (self->combattarget)
	{
		edict_t *target;

		target = NULL;

		while ((target = G_Find(target, FOFS(targetname),
						self->combattarget)) != NULL)
		{
			if (strcmp(target->classname, "point_combat") != 0)
			{
				gi.dprintf("%s at (%i %i %i) has a bad combattarget %s : %s at (%i %i %i)\n",
						self->classname, (int)self->s.origin[0], (int)self->s.origin[1],
						(int)self->s.origin[2], self->combattarget, target->classname,
						(int)target->s.origin[0], (int)target->s.origin[1],
						(int)target->s.origin[2]);
			}
		}
	}

	/* allow spawning dead */
	spawn_dead = self->spawnflags & SPAWNFLAG_MONSTER_DEAD;

	if (self->target)
	{
		self->goalentity = self->movetarget = G_PickTarget(self->target);

		if (!self->movetarget)
		{
			gi.dprintf("%s can't find target %s at %s\n", self->classname,
					self->target, vtos(self->s.origin));
			self->target = NULL;
			self->monsterinfo.pausetime = HOLD_FOREVER;

			if (!self->monsterinfo.c_mode)	// Not in cinematic mode
				G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
			else
				G_QPostMessage(self, MSG_C_IDLE1, PRI_DIRECTIVE, MSG_C_IDLE1_FORMAT,0,0,0,NULL,NULL);
		}
		else if (strcmp(self->movetarget->classname, "path_corner") == 0)
		{
			if (self->classID != CID_SERAPH_OVERLORD)
			{
				VectorSubtract (self->goalentity->s.origin, self->s.origin, v);
				self->ideal_yaw = self->s.angles[YAW] = vectoyaw(v);
				gi.dprintf("Monster start go to walk\n");
				G_QPostMessage(self, MSG_WALK, PRI_DIRECTIVE, NULL);
				self->monsterinfo.pausetime = 0;
			}
			else
			{
				self->goalentity = self->movetarget = NULL;
				self->monsterinfo.pausetime = HOLD_FOREVER;
				if (!self->monsterinfo.c_mode)	// Not in cinematic mode
					G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
				else
					G_QPostMessage(self, MSG_C_IDLE1, PRI_DIRECTIVE, MSG_C_IDLE1_FORMAT,0,0,0,NULL,NULL);
			}
			self->target = NULL;
		}
		else
		{
			self->goalentity = self->movetarget = NULL;
			self->monsterinfo.pausetime = HOLD_FOREVER;
			if (!self->monsterinfo.c_mode)	// Not in cinematic mode
				G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
			else
				G_QPostMessage(self, MSG_C_IDLE1, PRI_DIRECTIVE, MSG_C_IDLE1_FORMAT,0,0,0,NULL,NULL);
		}
	}
	else
	{
		self->monsterinfo.pausetime = HOLD_FOREVER;
		if (self->monsterinfo.aiflags & AI_EATING)
		{
			G_QPostMessage(self, MSG_EAT, PRI_DIRECTIVE, NULL);
		}
		else
		{
			if (!self->monsterinfo.c_mode)	// Not in cinematic mode
				G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
			else
				G_QPostMessage(self, MSG_C_IDLE1, PRI_DIRECTIVE, MSG_C_IDLE1_FORMAT, 0, 0, 0, NULL, NULL);
		}
	}

	if (spawn_dead)
	{
		int lastframe = 0;
		mmove_t *move;
		vec3_t f;

		/* to spawn dead, we'll mimick them dying naturally */
		self->health = 0;

		VectorCopy(self->s.origin, f);

		if (self->die)
		{
			self->die(self, self, self, 0, vec3_origin);
		}

		if (!self->inuse)
		{
			return;
		}

		move = self->monsterinfo.currentmove;
		if (move)
		{
			int firstframe, i;

			firstframe = move->firstframe;
			lastframe = move->lastframe;

			if (lastframe < firstframe)
			{
				firstframe = move->lastframe;
				lastframe = move->firstframe;
			}

			/* static move */
			for (i = firstframe; i < lastframe; i++)
			{
				self->s.frame = i;

				if (move->frame[i - firstframe].thinkfunc)
				{
					move->frame[i - firstframe].thinkfunc(self);
				}

				if (!self->inuse)
				{
					return;
				}
			}

			if (move->endfunc)
			{
				move->endfunc(self);
			}
		}
		else if (self->monsterinfo.action)
		{
			int firstframe;

			firstframe = self->monsterinfo.firstframe;

			if (self->monsterinfo.numframes > 0)
			{
				lastframe = firstframe + self->monsterinfo.numframes - 1;
			}
			else
			{
				lastframe = firstframe - self->monsterinfo.numframes - 1;
			}
		}

		if (!self->inuse)
		{
			return;
		}

		if (self->monsterinfo.dead_frame)
		{
			self->s.frame = self->monsterinfo.dead_frame;
		}
		else
		{
			self->s.frame = lastframe;
		}

		VectorCopy(f, self->s.origin);
		gi.linkentity(self);
	}
	else
	{
		self->think = monster_think;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
walkmonster_start_go(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN) && (level.time < 1))
	{
		M_droptofloor(self);

		if (self->groundentity)
		{
			if (!M_walkmove(self, 0, 0))
			{
				gi.dprintf("%s in solid at %s\n", self->classname,
						vtos(self->s.origin));
			}
		}
	}

	if (!self->yaw_speed)
	{
		self->yaw_speed = 20;
	}

	if (!self->viewheight)
	{
		self->viewheight = 25;
	}

	if (self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN)
	{
		monster_triggered_start(self);
	}
	else
	{
		monster_start_go(self);
	}
}

void
walkmonster_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->think = walkmonster_start_go;
	monster_start(self);
}

void
flymonster_start_go(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!M_walkmove(self, 0, 0))
	{
		gi.dprintf("%s in solid at %s\n", self->classname, vtos(self->s.origin));
	}

	if (!self->yaw_speed)
	{
		self->yaw_speed = 10;
	}

	if (!self->viewheight)
	{
		self->viewheight = 25;
	}

	if (self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN)
	{
		monster_triggered_start(self);
	}
	else
	{
		monster_start_go(self);
	}
}

void
flymonster_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->flags |= FL_FLY;
	self->think = flymonster_start_go;
	monster_start(self);
}

void
swimmonster_start_go(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->yaw_speed)
	{
		self->yaw_speed = 10;
	}

	if (!self->viewheight)
	{
		self->viewheight = 10;
	}

	if (self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN)
	{
		monster_triggered_start(self);
	}
	else
	{
		monster_start_go(self);
	}
}

void
swimmonster_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->flags |= FL_SWIM;
	self->think = swimmonster_start_go;
	M_CatagorizePosition(self);
	monster_start(self);
}

void stationarymonster_start_go(edict_t *self);

void
stationarymonster_triggered_spawn(edict_t *self)
{
	if (!self)
	{
		return;
	}

	KillBox(self);

	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_NONE;
	self->svflags &= ~SVF_NOCLIENT;
	self->air_finished = level.time + 12;
	gi.linkentity(self);

	monster_start_go(self);

	if (self->enemy && !(self->spawnflags & SPAWNFLAG_MONSTER_AMBUSH) &&
		!(self->enemy->flags & FL_NOTARGET))
	{
		if (!(self->enemy->flags & FL_DISGUISED))
		{
			FoundTarget(self, false);
		}
		else
		{
			self->enemy = NULL;
		}
	}
	else
	{
		self->enemy = NULL;
	}
}

void
stationarymonster_triggered_spawn_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	/* we have a one frame delay here so we don't telefrag the guy who activated us */
	self->think = stationarymonster_triggered_spawn;
	self->nextthink = level.time + FRAMETIME;

	if (activator->client)
	{
		self->enemy = activator;
	}

	self->use = monster_use;
}

static void
stationarymonster_triggered_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT;
	self->nextthink = 0;
	self->use = stationarymonster_triggered_spawn_use;
}

void
stationarymonster_start_go(edict_t *self)
{

	if (!self)
	{
		return;
	}

	if (!self->yaw_speed)
	{
		self->yaw_speed = 20;
	}

	if (self->spawnflags & SPAWNFLAG_MONSTER_TRIGGER_SPAWN)
	{
		stationarymonster_triggered_start(self);
	}
	else
	{
		monster_start_go(self);
	}
}

void
stationarymonster_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->think = stationarymonster_start_go;
	monster_start(self);
}

void
monster_done_dodge(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.aiflags &= ~AI_DODGING;
}

/*
====================================================================
void pitch_roll_for_slope (edict_t *forwhom, vec3_t *slope)

MG

This will adjust the pitch and roll of a monster to match
a given slope - if a non-'0 0 0' slope is passed, it will
use that value, otherwise it will use the ground underneath
the monster.  If it doesn't find a surface, it does nothinh\g
and returns.
====================================================================
*/
void
pitch_roll_for_slope (edict_t *forwhom, vec3_t *pass_slope)
{
	vec3_t	slope;
	vec3_t	nvf, ovf, ovr, startspot, endspot, new_angles = { 0, 0, 0 };
	float	pitch, mod, dot;

	if (!pass_slope)
	{
		trace_t trace;

		VectorCopy(forwhom->s.origin, startspot);
		startspot[2] += forwhom->mins[2];
		VectorCopy(startspot, endspot);
		endspot[2] -= 300;
		trace = gi.trace(forwhom->s.origin, vec3_origin, vec3_origin, endspot, forwhom, MASK_SOLID);

		if (trace.fraction==1.0)
			return;

		if (Vec3IsZero(trace.plane.normal))
			return;

		VectorCopy(trace.plane.normal, slope);
	}
	else {
		VectorCopy(*pass_slope, slope); // jmarshall: switched pass_slope to a pointer to match function prototype.
	}


//C stuff

	AngleVectors(forwhom->s.angles, ovf, ovr, NULL);

	VectoAngles(slope, new_angles);
	pitch = new_angles[PITCH] - 90;
	new_angles[ROLL] = new_angles[PITCH] = 0;

	AngleVectors(new_angles, nvf, NULL, NULL);

	mod = DotProduct(nvf, ovr);

	if (mod<0)
		mod = -1;
	else
		mod = 1;

	dot = DotProduct(nvf, ovf);

	forwhom->s.angles[PITCH] = dot * pitch;
	forwhom->s.angles[ROLL] = (1-Q_fabs(dot)) * pitch * mod;
}

//JWEIER START HELPER BLOCK

/*----------------------------------------------------------------------------------------------------------------

	Monster Helper Functions

----------------------------------------------------------------------------------------------------------------*/

/*====================================================================================================================

	void M_Touch

		Tests to see whether the thing touching it is on its head, and if so, it tries to correct that situation.

		Returns:

		All parameters are passed to the function from the touch callback

======================================================================================================================*/

void M_Touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf)
{
	vec3_t	pos1, pos2, dir;
	float	zdiff;

	if ((other->svflags & SVF_MONSTER) || (!Q_stricmp(other->classname, "player")))
	{
		VectorCopy(other->s.origin, pos1);
		pos1[2] += other->mins[2];

		VectorCopy(self->s.origin, pos2);
		pos2[2] += self->maxs[2];

		zdiff = pos1[2] - pos2[2];

		// On top
		if (zdiff >= 0 )
		{
			//We want the full magnitude of the vector, not just drop magnitude
			VectorCopy(other->velocity, dir);

			if (!irand(0, 9))//10% chance
			{
				int damage;

				damage = irand(1, 3);
				gi.dprintf("%s doing %d damage to %s by standing on it\n", other->classname, damage, self->classname);

				T_Damage (self, other, other, dir, pos2, vec3_origin, damage, 0, DAMAGE_NO_KNOCKBACK|DAMAGE_AVOID_ARMOR,MOD_DIED);
			}

			//Setup a random velocity for the first entity
			other->velocity[0] = flrand(100.0, 150.0);
			other->velocity[1] = flrand(100.0, 150.0);
			other->velocity[2] += 110;

			//Randomly reverse those random numbers
			if (irand(0,1))
				VectorScale(other->velocity, -1, other->velocity);
		}
	}
}

/*====================================================================================================================

	edict_t *M_CheckMeleeHit

		Test a melee strike to see if it has hit its target.

		Returns:	"trace.ent" if a valid entity is struck (may not be intended target)
					"NULL" if nothing hit
					"attacker" if hit a wall, but no entity (used for spark effects)

		attacker	-	the entity attacking
		max_dist	-	the distance it checks forward
		trace		-	passed parameter filled with the trace information (can be overkill, or very useful)

======================================================================================================================*/

edict_t	*M_CheckMeleeHit( edict_t *attacker, float max_dist, trace_t *trace )
{
	vec3_t		targPos, vf;

	//Trace forward the maximum amount of the melee distance
	AngleVectors(attacker->s.angles, vf, NULL, NULL);
	VectorMA(attacker->s.origin, max_dist, vf, targPos);

	*trace = gi.trace(attacker->s.origin, attacker->mins, attacker->maxs, targPos, attacker, MASK_MONSTERSOLID);

	//Check to see if the trace was successful (miss)
	if (trace->fraction < 1)
	{
		//Check an entity collision
		if (trace->ent)
		{
			//Can take damage, so pass it back
			if (trace->ent->takedamage)
			{
				//VectorCopy(trace.endpos, hitPos);
				return trace->ent;
			}
		}

		//Wasn't an entity, but we were blocked (world brush)
		return attacker;
	}

	//Nothing found (missed)
	return NULL;
}

/*====================================================================================================================

	edict_t *M_CheckMeleeLineHit

		Test a melee attack along a directed line.

		Returns:	"trace.ent" if a valid entity is struck (may not be intended target)
					"NULL" if nothing hit
					"attacker" if hit a wall, but no entity (used for spark effects)

		attacker	-	what's attacking
		start		-	starting position of the attack (offsets from the character (f,r,u)
		end			-	ending position of the attack (offsets from the character (f,r,u)
		mins, maxs	-	the size of the box to trace by
		trace		-	passed parameter filled with the trace information (can be overkill, or very useful)

======================================================================================================================*/

edict_t	*M_CheckMeleeLineHit( edict_t *attacker, vec3_t start, vec3_t end, vec3_t mins, vec3_t maxs, trace_t *trace, vec3_t direction)
{
	vec3_t		startv, endv, midv, swipedir,
				vf, vr, vu;

	//Apply the offsets to the positions passed
	AngleVectors(attacker->s.angles, vf, vr, vu);

	VectorMA(attacker->s.origin, start[0], vf, startv);
	VectorMA(startv, start[1], vr, startv);
	VectorMA(startv, start[2], vu, startv);

	VectorMA(attacker->s.origin, end[0], vf, endv);
	VectorMA(endv, end[1], vr, endv);
	VectorMA(endv, end[2], vu, endv);

	VectorSubtract(endv, startv, swipedir);
	//make sure line to start of swipe is clear
	*trace = gi.trace(attacker->s.origin, mins, maxs, startv, attacker, MASK_SHOT);

	if (trace->fraction == 1.0)//line to start of trace not blocked
	{
		*trace = gi.trace(startv, mins, maxs, endv, attacker, MASK_SHOT);//MASK_MONSTERSOLID);
	}

	if (trace->fraction == 1.0)
	{//hit nothing, trace to middle of line from origin to see if reached too far
		VectorMA(startv, 0.5, swipedir, midv);
		*trace = gi.trace(attacker->s.origin, mins, maxs, midv, attacker, MASK_SHOT);
	}

	if (trace->fraction == 1.0)
	{//Last Chance: trace to end of swipe from origin to see if reached too far
		*trace = gi.trace(attacker->s.origin, mins, maxs, endv, attacker, MASK_SHOT);
	}

	VectorNormalize(swipedir);
	if (direction)
		VectorCopy(swipedir, direction);

	//Check to see if the trace was successful (miss)
	if (trace->fraction < 1 || trace->startsolid || trace->allsolid)
	{
		//Check an entity collision
		if (trace->ent)
		{
			//Can take damage, so pass it back
			if (trace->ent->takedamage)
				return trace->ent;
		}

		//Wasn't an entity, but we were blocked (world brush)
		return attacker;
	}

	//Nothing found (missed)
	return NULL;
}

/*====================================================================================================================

	float M_DistanceToTarget

		Make sure we have a live enemy, and then return a distance to him.

		Returns:	distance to target

		self	-	what's attacking
		target	-	what were looking for

======================================================================================================================*/

float M_DistanceToTarget ( edict_t *self, edict_t *target )
{
	vec3_t	vec;

	assert (target);

	VectorSubtract(target->s.origin, self->s.origin, vec);

	return VectorLength(vec);
}

/*====================================================================================================================

	qboolean M_ValidTarget

		Make sure we have a live enemy, and then return a distance to it.

		Returns:	true if the enemy is valid, false if it is dead.

		self	-	what's attacking
		target	-	what were looking for

======================================================================================================================*/

static qboolean M_ValidOldEnemy (edict_t *self)
{
	if (!self->oldenemy)
		return false;

	if (self->oldenemy->health <= 0 || self->oldenemy == self)
		return false;

	if (self->monsterinfo.last_successful_enemy_tracking_time + MONSTER_SEARCH_TIME < level.time)
		if (!visible(self, self->oldenemy))
			return false;

	self->monsterinfo.aiflags &= ~AI_STRAIGHT_TO_ENEMY;
	self->enemy = self->goalentity = self->oldenemy;
	self->oldenemy = NULL;
	return true;
}

qboolean M_ValidTarget( edict_t *self, edict_t *target )
{
	qboolean	checkold = false;

	if (self->oldenemy_debounce_time > 0)
	{
		if (self->oldenemy_debounce_time < level.time)
		{
			self->oldenemy_debounce_time = -1;
			if (M_ValidOldEnemy(self))
				return true;
		}
	}

	if (target == self->enemy)
		checkold = true;

	if (!target)
	{
		self->monsterinfo.aiflags &= ~AI_STRAIGHT_TO_ENEMY;

		if (checkold)
			if (M_ValidOldEnemy(self))
				return true;

		if (!FindTarget(self))
			return false;

		target = self->enemy;
	}

	if (!target)
		return false;

	//See if the target has died
	if (target->health <= 0 || target == self)
	{
		self->monsterinfo.aiflags &= ~AI_STRAIGHT_TO_ENEMY;
		//See if there is another valid target to go after
		if (checkold)
			if (M_ValidOldEnemy(self))
				return true;

		if (!FindTarget(self))
		{
			if (self->enemy)
				self->oldenemy = self->enemy;
			self->enemy = NULL;
			return false;
		}
	}

	if (coop->value)
	{
		if (self->monsterinfo.awake)
		{
			if (self->enemy && self->monsterinfo.coop_check_debounce_time < level.time)
			{
				int		c_dist[MAX_CLIENTS];
				float	e_dist;
				int		i;
				edict_t	*newenemy = NULL;
				edict_t	*client = NULL;

				//only do this check once a second per monster
				self->monsterinfo.coop_check_debounce_time = level.time + 1;

				e_dist = M_DistanceToTarget(self, self->enemy);

				for(i = 0; i <= game.maxclients; i++)
				{
					c_dist[i] = INT_MAX;

					client = &g_edicts[i];
					if (client->client && client->health > 0)
					{
						c_dist[i] = M_DistanceToTarget(self, client);
					}
				}

				for(i = 0; i <= game.maxclients; i++)
				{
					if (c_dist[i] < e_dist)
					{
						client = &g_edicts[i];
						if (visible(self, client))
						{
							newenemy = client;
							e_dist = c_dist[i];
						}
					}
				}

				if (newenemy)
				{
					if (self->enemy->client && self->enemy->health > 0)
						self->oldenemy = self->enemy;

					self->enemy = newenemy;
					FoundTarget(self, false);
					self->monsterinfo.searchType = SEARCH_COMMON;
				}
			}
		}
	}

	return true;
}

/*====================================================================================================================

	int M_PredictTargetEvasion

		Predicts where the target will be a few frames later based on current velocity and facing, and predicts where
		the attacker will be at that same time.  It then decides whether or not it will be able to melee from there.
		This is necessary for melee striking creatures who tend to run up to the player, swing, then stand for a few
		frames while the player backs up.

		NOTE:	Does not detect whether or not a target and attacker will collide during the course of movement, but ai_run will
				find this for us.

		Returns:	0 - target will be out of range at end of movements (suggest: run after)
					1 - target will be within range at the end of the movements at current velocities (suggest: continue motion)

		attacker	-	the entity pursuing the target
		target		-   what's being pursued
		pursue_vel  -	attacker's desired movement velocity (passed as parameter so an average velocity for frames can be used)
		evade_vel	-   target's estimated evade velocity (again, passed as parameter in case you have special knowledge of a movement)
		strike_dist	-	maximum distance a melee attack can occur at, this is the range checked at the end of prediction
		pred_frames -	number of frames (1/10th second) to predict over (prediction accuracy decreases over large amounts of time)

======================================================================================================================*/

int M_PredictTargetEvasion( edict_t *attacker, edict_t *target, vec3_t pursue_vel, vec3_t evade_vel, float strike_dist, float pred_frames )
{
	vec3_t		pTargetPos, pAttackPos, targetMove, attackMove, vec;
	float		dist, targetDist, attackDist;

	//Setup the movement directions
	VectorCopy(pursue_vel, attackMove);
	VectorCopy(evade_vel, targetMove);

	//Setup the distances of attack
	attackDist = VectorNormalize(attackMove);
	targetDist = VectorNormalize(targetMove);

	//Obtain movement per frame, then apply it over the number of predicted frames
	attackDist = pred_frames * (attackDist * FRAMETIME);
	targetDist = pred_frames * (targetDist * FRAMETIME);

	VectorMA(attacker->s.origin, attackDist, attackMove, pAttackPos);
	VectorMA(target->s.origin, targetDist, targetMove, pTargetPos);

	//Find the distance between them
	VectorSubtract(pAttackPos, pTargetPos, vec);
	dist = VectorLength(vec);

	//If dist is too far, we won't hit
	if (dist > strike_dist)
		return 0;

	return 1;
}

/*====================================================================================================================

	vec3_t M_PredictTargetPosition

		Predicts where the target will be a few frames later based on current velocity and facing.

		NOTE:	Does not detect whether or not a target and attacker will collide during the course of movement, but ai_run will
				find this for us.

		Returns:	Position the target may be at in the predicted period

		target		-   what's being pursued
		evade_vel	-   target's estimated evade velocity (again, passed as parameter in case you have special knowledge of a movement)
		pred_frames -	number of frames (1/10th second) to predict over (prediction accuracy decreases over large amounts of time)
		pTargetPos	-	where the enemy will be

======================================================================================================================*/

void M_PredictTargetPosition( edict_t *target, vec3_t evade_vel, float pred_frames, vec3_t	pTargetPos)
{
	vec3_t	targetMove;
	float	targetDist;

	//Setup the movement directions
	VectorCopy(evade_vel, targetMove);

	//Setup the distances of attack
	targetDist = VectorNormalize(targetMove);

	//Obtain movement per frame, then apply it over the number of predicted frames
	targetDist = pred_frames * (targetDist * FRAMETIME);

	VectorMA(target->s.origin, targetDist, targetMove, pTargetPos);
}

/*====================================================================================================================

	void M_StartDeath

		Sets various states and sets up the monster to play his death frames.  Passing -1 in the sound field will
		skip the sound playing

		Returns:

		self	-	the entity dying
		sound	-	the sound ID to play, -1 if no sound

======================================================================================================================*/

void M_StartDeath( edict_t *self, int animID)
{
	self->msgHandler = DeadMsgHandler;

	/*if (self->monsterinfo.aiflags & AI_DONT_THINK)
	{
		SetAnim(self, animID);
		return;
	}*/

	//Dead but still being hit
	if (self->deadflag == DEAD_DEAD)
		return;

	self->deadflag = DEAD_DEAD;

	//gib death
	if (self->health <= -80)
	{
		//The monster much check and play its own sound if a gib occured
		self->think = BecomeDebris;
		self->nextthink = level.time + FRAMETIME;
		return;
	}
}

/*====================================================================================================================

	void M_EndDeath

		The monster is dead completely.  Set all information to reflect this.

		Returns:

		self	-	the entity that is dead

======================================================================================================================*/

void M_EndDeath( edict_t *self)
{
	self->mood_nextthink = -1;//never mood_think again
	self->maxs[2] = self->mins[2] + 16;

	if (self->s.effects & EF_ON_FIRE)
	{
		self->think = M_EndDeath;
		self->nextthink = level.time + 1.0;
		self->s.effects &= ~EF_ON_FIRE;
	}
	else
	{
		self->think = NULL;
		self->nextthink = -1;//stop thinkin'

		G_RemoveEffects(self, FX_REMOVE_EFFECTS);
	}
	self->s.effects |= EF_DISABLE_EXTRA_FX;

	gi.linkentity(self);
}


/*====================================================================================================================

	int M_FindSupport

		Look for monsters of a similar race around the current position of this monster.

		Returns:	Number of monsters around the current monster

		range	-	The radius to check inside

======================================================================================================================*/

int M_FindSupport( edict_t *self, int range )
{
	edict_t *ent = NULL;
	int		numSupport = 0;

	while ((ent = newfindradius(ent, self->s.origin, range)) != NULL)
	{
		if (ent==self)
			continue;

		if (ent->classID != self->classID)
			continue;

		if (ent->health <= 0)
			continue;

		numSupport++;
	}

	return numSupport;
}

/*====================================================================================================================

	qboolean M_FindSupport

		Look for monsters of a similar race and if they are already trying to alert others

		Returns:	Whether or not to alert other monsters

		range	-	The radius to check inside

======================================================================================================================*/

qboolean M_CheckAlert( edict_t *self, int range )
{
	edict_t *ent = NULL;

	while ((ent = newfindradius(ent, self->s.origin, range)) != NULL)
	{
		if (ent==self)
			continue;

		if (ent->classID != self->classID)
			continue;

		if (ent->enemy != self->enemy)
			continue;

		if (ent->health <= 0)
			continue;

		if (ent->monsterinfo.sound_finished < level.time || ent->monsterinfo.sound_pending)
			continue;

		return false;
	}

	return true;
}

/*----------------------------------------------------------------------
	Generic Jump
-----------------------------------------------------------------------*/

void M_jump(edict_t *self, G_Message_t *msg)
{
	vec3_t	jvec, fwd;
	float	dist;

	if (!self->goalentity)
		return;

	if (self->spawnflags&MSF_FIXED)
		return;

	dist = M_DistanceToTarget(self, self->goalentity);

	if (dist > 256)
		return;

	self->jump_time = level.time + 0.5;

	AngleVectors(self->s.angles, fwd, NULL, NULL);
	VectorScale(fwd, 256, jvec);
	jvec[2] += 101;

	if (classStatics[self->classID].msgReceivers[MSG_CHECK_MOOD])
	{
		VectorCopy(jvec, self->movedir);
		self->ai_mood = AI_MOOD_JUMP;//don't technically need this line
		self->mood_nextthink = level.time + 0.5;
		//as an alternative, call self->forced_jump(self);
		G_QPostMessage(self, MSG_CHECK_MOOD, PRI_DIRECTIVE, MSG_CHECK_MOOD_FORMAT, AI_MOOD_JUMP);
	}
	else
		VectorCopy(jvec, self->velocity);
}

// get the dismember message and send it to my dismember code

void MG_parse_dismember_msg(edict_t *self, G_Message_t *msg)
{
	HitLocation_t	HitLocation;
	int			damage;

	if (!self->monsterinfo.dismember)
	{
		gi.dprintf("ERROR: %s with dismember message handler but no dismember function\n", self->classname);

		return;
	}

	G_ParseMsgParms(msg, MSG_DISMEMBER_FORMAT, &damage, &HitLocation);

	self->monsterinfo.dismember(self, damage, HitLocation);
}

/*----------------------------------------------------------------------
	Generic Monster Reaction to being alerted
-----------------------------------------------------------------------*/
qboolean defaultMonsterAlerted (edict_t *self, alertent_t *alerter, edict_t *enemy)//I don't understand why I get a warning here...
{
	if (self->alert_time < level.time)
	{//not already alerted
		if (!(alerter->alert_svflags&SVF_ALERT_NO_SHADE) && skill->value < 3.0 && !(self->monsterinfo.aiflags & AI_NIGHTVISION))
		{
			if (enemy->light_level < flrand(6, 77))
			{
				return false;
			}
		}
	}

	if (alerter->lifetime < level.time + 2)
		self->alert_time = level.time + 2;//be ready for 2 seconds to wake up if alerted again
	else
		self->alert_time = alerter->lifetime;//be alert as long as the alert sticks around

	if (enemy->svflags&SVF_MONSTER)
		self->enemy = alerter->enemy;
	else
		self->enemy = enemy;

	FoundTarget(self, true);
	return true;
}


/*
===============
MG_ChangePitchForZVel

===============
*/
float MG_ChangePitch(edict_t *self, float ideal, float speed)
{
	float	current;
	float	move;

	current = anglemod(self->s.angles[PITCH]);
	ideal = anglemod(ideal);

	if (current == ideal)
		return false;

	move = ideal - current;
	if (ideal > current)
	{
		if (move >= 180)
			move = move - 360;
	}
	else
	{
		if (move <= -180)
			move = move + 360;
	}
	if (move > 0)
	{
		if (move > speed)
			move = speed;
	}
	else
	{
		if (move < -speed)
			move = -speed;
	}

	self->s.angles[PITCH] = anglemod (current + move);
	return move;
}

float MG_ChangePitchForZVel(edict_t *self, float speed, float cap_vel, float max_angle)
{
	float	ideal;

	ideal = self->velocity[PITCH];

	if (fabs(ideal) > cap_vel)
	{
		if (ideal > 0)
			ideal = max_angle;
		else
			ideal = -max_angle;
	}
	else
		ideal = ideal/cap_vel * max_angle;

	return MG_ChangePitch(self, ideal, 10);
}


/*
===============
MG_SetNormalizeVelToGoal

===============
*/
void MG_SetNormalizeVelToGoal(edict_t *self, vec3_t vec)
{
	vec3_t		targVec;
	qboolean	charge_enemy = false;

	if (self->monsterinfo.aiflags&AI_STRAIGHT_TO_ENEMY && self->enemy)
		charge_enemy = true;

	if (self->monsterinfo.searchType == SEARCH_BUOY && !charge_enemy)
	{
		if (mgai_debug->value)
			gi.dprintf("Vec to navgoal!\n");

		if (self->buoy_index < 0 || self->buoy_index > level.active_buoys)
		{
			gi.dprintf("Error: SEARCH_BUOY but invalid index!!!\n");

			VectorClear(vec);
			return;
		}

		VectorCopy(level.buoy_list[self->buoy_index].origin, self->monsterinfo.nav_goal);
		VectorSubtract(self->monsterinfo.nav_goal, self->s.origin, vec);
	}
	else if (self->goalentity && !charge_enemy)
	{
		if (mgai_debug->value)
			gi.dprintf("Vec to goalentity!\n");

		if (self->goalentity == self->enemy && self->ai_mood_flags & AI_MOOD_FLAG_PREDICT)
		{//predict where he's goin
			M_PredictTargetPosition( self->enemy, self->enemy->velocity, 8, targVec);
		}
		else
		{
			VectorCopy(self->goalentity->s.origin, targVec);
		}

		VectorSubtract(targVec, self->s.origin, vec);
	}
	else if (self->enemy)
	{
		if (mgai_debug->value)
			gi.dprintf("Vec to enemy!\n");

		if (self->ai_mood_flags & AI_MOOD_FLAG_PREDICT)
		{//predict where he's goin
			M_PredictTargetPosition( self->enemy, self->enemy->velocity, 8, targVec);
		}
		else
		{
			VectorCopy(self->enemy->s.origin, targVec);
		}

		VectorSubtract(targVec, self->s.origin, vec);
	}
	else
	{
		if (mgai_debug->value)
			gi.dprintf("No goal to face!\n");

		VectorClear(vec);
		return;
	}

	VectorNormalize(vec);
}

/*====================================================================================================================

	void M_ShowLifeMeter

		Overides the lung meter and displays the creature's life meter to all clients

		Returns:	Nothing

======================================================================================================================*/

#define LIFEBAR_SCALE 16

void M_ShowLifeMeter( edict_t *self, int value, int max_value )
{
	int i;

	//Update all clients
	for (i = 0 ; i < maxclients->value  ; i++)
	{
		gclient_t *client;

		client = &game.clients[i];
		client->ps_rrstats[STAT_LIFEBAR_XSIZE]  = (max_value / LIFEBAR_SCALE);
		client->ps_rrstats[STAT_LIFEBAR_YSIZE]  = 16;
		client->ps_rrstats[STAT_LIFEBAR_ICON] = gi.imageindex("icons/powerup.m8");
		client->ps_rrstats[STAT_LIFEBAR_BACK]  = gi.imageindex("icons/lifebar_back.m8");
		if (max_value)
		{
			client->ps_rrstats[STAT_LIFEBAR_VALUE] = (100 * value) / max_value;
		}
		else
		{
			client->ps_rrstats[STAT_LIFEBAR_VALUE] = 0;
		}
	}
}

void
trigger_health_relay_use(edict_t *self, edict_t *other, edict_t *activator)
{
	float percent_health;

	if (!self || !other || other->max_health <= 0)
	{
		return;
	}

	percent_health = Q_clamp(other->health / (float)other->max_health, 0.f, 1.f);

	/* not ready to trigger yet */
	if (percent_health > self->speed)
	{
		return;
	}

	/* fire! */
	G_UseTargets(self, activator);

	/* kill self */
	G_FreeEdict(self);
}

/*
 * QUAKED trigger_health_relay (1.0 1.0 0.0) (-8 -8 -8) (8 8 8)
 *
 * Special type of relay that fires when a linked object is reduced
 * beyond a certain amount of health.
 *
 * It will only fire once, and free itself afterwards.
 */
void
SP_trigger_health_relay(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->targetname)
	{
		gi.dprintf("%s missing targetname at %s\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	if (self->speed < 0 || self->speed > 100)
	{
		gi.dprintf("%s has bad 'speed' (health percentage); must be between 0 and 100, inclusive at %s\n",
			self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->svflags |= SVF_NOCLIENT;
	self->use = trigger_health_relay_use;
}
