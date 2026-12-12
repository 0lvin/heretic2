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
 * Miscellaneos entities, functs and functions.
 *
 * =======================================================================
 */

#include "header/local.h"

#define SPAWNFLAG_POINT_COMBAT_HOLD 1
#define SPAWNFLAG_WALL_TRIGGER_SPAWN 1
#define SPAWNFLAG_WALL_TOGGLE 2
#define SPAWNFLAG_WALL_START_ON 4
#define SPAWNFLAG_WALL_ANIMATED 8
#define SPAWNFLAG_WALL_ANIMATED_FAST 16
#include "monster/misc/player.h"

int debristhisframe;
int gibsthisframe;

/*
 * QUAKED func_group (0 0 0) ?
 * Used to group brushes together just for editor convenience.
 */

/* ===================================================== */

void
Use_Areaportal(edict_t *ent, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!ent)
	{
		return;
	}

	ent->count ^= 1; /* toggle state */
	gi.SetAreaPortalState(ent->style, ent->count);
}

/*
 * QUAKED func_areaportal (0 0 0) ?
 *
 * This is a non-visible object that divides the world into
 * areas that are seperated when this portal is not activated.
 * Usually enclosed in the middle of a door.
 */
void
SP_func_areaportal(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->use = Use_Areaportal;
	ent->count = 0; /* always start closed; */
}

/* ===================================================== */

static void
VelocityForDamage(int damage, vec3_t v)
{
	v[0] = 100.0 * crandom();
	v[1] = 100.0 * crandom();
	v[2] = 200.0 + 100.0 * random();

	if (damage < 50)
	{
		VectorScale(v, 0.7, v);
	}
	else
	{
		VectorScale(v, 1.2, v);
	}
}

void
ClipGibVelocity(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->velocity[0] < -300)
	{
		ent->velocity[0] = -300;
	}
	else if (ent->velocity[0] > 300)
	{
		ent->velocity[0] = 300;
	}

	if (ent->velocity[1] < -300)
	{
		ent->velocity[1] = -300;
	}
	else if (ent->velocity[1] > 300)
	{
		ent->velocity[1] = 300;
	}

	if (ent->velocity[2] < 200)
	{
		ent->velocity[2] = 200; /* always some upwards */
	}
	else if (ent->velocity[2] > 500)
	{
		ent->velocity[2] = 500;
	}
}

/* ===================================================== */

void
gib_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.frame++;
	self->nextthink = level.time + FRAMETIME;

	if (self->s.frame == 10)
	{
		self->think = G_FreeEdict;
		self->nextthink = level.time + 8 + random() * 10;
	}
}

void
gib_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane,
		const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	if (!self->groundentity)
	{
		return;
	}

	self->touch = NULL;

	if (plane)
	{
		vec3_t normal_angles, right;

		gi.sound(self, CHAN_VOICE, gi.soundindex(
						"misc/fhit3.wav"), 1, ATTN_NORM, 0);

		vectoangles(plane->normal, normal_angles);
		AngleVectors(normal_angles, NULL, right, NULL);
		vectoangles(right, self->s.angles);

		if (self->s.modelindex == sm_meat_index)
		{
			self->s.frame++;
			self->think = gib_think;
			self->nextthink = level.time + FRAMETIME;
		}
	}
}

void
gib_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
		int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

#include "header/g_defaultmessagehandler.h"
#include "common/h2rand.h"
#include "header/g_monster.h"
#include "header/g_teleport.h"
#include "header/g_hitlocation.h"
#include "monster/stats/stats.h"
#include "header/g_playstats.h"

void ED_CallSpawn(edict_t *ent);

extern	vec3_t	mins;

#define CAMERA_SCRIPTED 2

/* For ambient sounds. */
typedef enum AmbientSoundID_e
{
	AS_NOTHING = 0,
	AS_FIRE,
	AS_WATERLAPPING,
	AS_SEAGULLS,
	AS_OCEAN,
	AS_BIRDS,
	AS_CRICKETS,
	AS_FROGS,
	AS_CRYING,
	AS_MOSQUITOES,
	AS_BUBBLES,    // 10

	AS_BELL,
	AS_FOOTSTEPS,
	AS_MOANS,
	AS_SEWERDRIPS,
	AS_WATERDRIPS,
	AS_HEAVYDRIPS,
	AS_SMALLFOUNTAIN,
	AS_LARGEFOUNTAIN,
	AS_SEWERWATER,
	AS_OUTSIDEWATERWAY,	// 20

	AS_WINDCHIME,
	AS_BIRD1,
	AS_BIRD2,
	AS_CAULDRONBUBBLE,
	AS_HUGEWATERFALL,
	AS_GONG,
	AS_MUDPOOL,
	AS_ROCKS,
	AS_WINDEERIE,
	AS_WINDNOISY,		// 30

	AS_WINDSOFTHI,
	AS_WINDSOFTLO,
	AS_WINDSTRONG1,
	AS_WINDSTRONG2,
	AS_WINDWHISTLE,
	AS_CONVEYOR,
	AS_BUCKETCONVEYOR,

	AS_CAVECREAK,
	AS_SPIT,		// 39

	AS_MAX
} AmbientSoundID_t;

int AndoriaSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_SMALLFOUNTAIN,
	AS_LARGEFOUNTAIN,
	AS_SEWERWATER,
	AS_OUTSIDEWATERWAY,
	AS_WINDCHIME,
};

int CloudSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_CAULDRONBUBBLE,
	AS_WINDEERIE,
	AS_WINDNOISY,
	AS_WINDSOFTHI,
	AS_WINDSOFTLO,
	AS_WINDSTRONG1,
	AS_WINDSTRONG2,
	AS_WINDWHISTLE,
};

int HiveSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_GONG,
	AS_WINDEERIE,
	AS_WINDNOISY,
	AS_WINDSOFTHI,
	AS_WINDSOFTLO,
	AS_WINDSTRONG1,
	AS_WINDSTRONG2,
	AS_WINDWHISTLE,
};

int MineSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_MUDPOOL,
	AS_ROCKS,
	AS_WINDEERIE,
	AS_WINDSOFTLO,
	AS_CONVEYOR,
	AS_BUCKETCONVEYOR,
	AS_CAVECREAK,
};

int SilverSpringSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_FIRE,
	AS_WATERLAPPING,
	AS_SEAGULLS,
	AS_OCEAN,
	AS_BIRDS,
	AS_CRICKETS,
	AS_FROGS,
	AS_CRYING,
	AS_MOSQUITOES,
	AS_BUBBLES,
	AS_BELL,
	AS_FOOTSTEPS,
	AS_MOANS,
	AS_SEWERDRIPS,
	AS_WATERDRIPS,
	AS_HEAVYDRIPS,
	AS_CAULDRONBUBBLE,
	AS_SPIT,
};

void
ThrowGib(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	edict_t *gib;
	vec3_t vd;
	vec3_t origin;
	vec3_t size;
	float vscale;

	if (!self)
	{
		return;
	}

	if (!gibname)
	{
		switch (type)
		{
			case GIB_NONE:
				/* no gib expected */
				return;
			case GIB_ORGANIC:
				gibname = "models/objects/gibs/sm_meat/tris.md2";
				break;
			case GIB_METALLIC:
				gibname = "models/objects/gibs/sm_metal/tris.md2";
				break;
			default:
				/* unknow gib */
				return;
		}
	}

	if (gibsthisframe >= MAX_GIBS)
	{
		return;
	}

	gib = G_SpawnOptional();

	if (!gib)
	{
		return;
	}

	gibsthisframe++;

	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	gib->s.origin[0] = origin[0] + crandom() * size[0];
	gib->s.origin[1] = origin[1] + crandom() * size[1];
	gib->s.origin[2] = origin[2] + crandom() * size[2];
	VectorCopy(self->rrs.scale, gib->rrs.scale);

	gi.setmodel(gib, gibname);
	gib->solid = SOLID_NOT;

	gi.CreateEffect(gib, FX_GIB_TRAIL, CEF_OWNERS_ORIGIN, gib->s.origin, NULL);

	gib->flags |= FL_NO_KNOCKBACK;
	gib->takedamage = DAMAGE_YES;
	gib->die = gib_die;

	if (type == GIB_ORGANIC)
	{
		gib->movetype = MOVETYPE_STEP;
		gib->touch = gib_touch;
		vscale = 0.5;
	}
	else
	{
		gib->movetype = MOVETYPE_STEP;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, gib->velocity);
	ClipGibVelocity(gib);
	gib->avelocity[0] = random() * 600;
	gib->avelocity[1] = random() * 600;
	gib->avelocity[2] = random() * 600;

	gib->think = G_FreeEdict;
	gib->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(gib);
}

void
ThrowHead(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	vec3_t vd;
	float vscale;

	if (!self)
	{
		return;
	}

	if (!gibname)
	{
		switch (type)
		{
			case GIB_NONE:
				/* no gib expected */
				return;
			case GIB_ORGANIC:
				gibname = "models/objects/gibs/head2/tris.md2";
				break;
			case GIB_METALLIC:
				gibname = "models/objects/gibs/gear/tris.md2";
				break;
			default:
				/* unknow gib */
				return;
		}
	}

	self->s.skinnum = 0;
	self->s.frame = 0;
	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex2 = 0;
	gi.setmodel(self, gibname);
	self->solid = SOLID_BBOX;
	self->s.effects |= EF_GIB;
	self->s.effects &= ~EF_FLIES;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;
	self->svflags &= ~SVF_MONSTER;
	self->takedamage = DAMAGE_YES;
	self->targetname = NULL;
	self->die = gib_die;

	// The entity still has the monsters clipmaks.
	// Reset it to MASK_SHOT to be on the save side.
	// (MASK_SHOT is used by xatrix)
	self->clipmask = MASK_SHOT;

	if (type == GIB_ORGANIC)
	{
		self->movetype = MOVETYPE_TOSS;
		self->touch = gib_touch;
		vscale = 0.5;
	}
	else
	{
		self->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, self->velocity);
	ClipGibVelocity(self);

	self->avelocity[YAW] = crandom() * 600;

	self->think = G_FreeEdict;
	self->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(self);
}

void
ThrowGibACID(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	edict_t *gib;
	vec3_t vd;
	vec3_t origin;
	vec3_t size;
	float vscale;

	if (!self || !gibname)
	{
		return;
	}

	gibsthisframe++;

	if (gibsthisframe > MAX_GIBS)
	{
		return;
	}

	gib = G_Spawn();

	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	gib->s.origin[0] = origin[0] + crandom() * size[0];
	gib->s.origin[1] = origin[1] + crandom() * size[1];
	gib->s.origin[2] = origin[2] + crandom() * size[2];

	/* gi.setmodel (gib, gibname); */
	gib->s.modelindex = gi.modelindex(gibname);

	gib->clipmask = MASK_SHOT;
	gib->solid = SOLID_BBOX;

	gib->s.effects |= EF_GREENGIB;
	/* note to self check this */
	gib->s.renderfx |= RF_FULLBRIGHT;
	gib->flags |= FL_NO_KNOCKBACK;
	gib->takedamage = DAMAGE_YES;
	gib->die = gib_die;
	gib->dmg = 2;
	gib->health = 250;

	if (type == GIB_ORGANIC)
	{
		gib->movetype = MOVETYPE_TOSS;
		vscale = 3.0;
	}
	else
	{
		gib->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, gib->velocity);
	ClipGibVelocity(gib);
	gib->avelocity[0] = random() * 600;
	gib->avelocity[1] = random() * 600;
	gib->avelocity[2] = random() * 600;

	gib->think = G_FreeEdict;
	gib->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(gib);
}

void
ThrowHeadACID(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	vec3_t vd;
	float vscale;

	if (!self || !gibname)
	{
		return;
	}

	self->s.skinnum = 0;
	self->s.frame = 0;
	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex2 = 0;
	gi.setmodel(self, gibname);

	self->clipmask = MASK_SHOT;
	self->solid = SOLID_BBOX;

	self->s.effects |= EF_GREENGIB;
	self->s.effects &= ~EF_FLIES;
	self->s.effects |= RF_FULLBRIGHT;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;
	self->svflags &= ~SVF_MONSTER;
	self->takedamage = DAMAGE_YES;
	self->die = gib_die;
	self->dmg = 2;

	if (type == GIB_ORGANIC)
	{
		self->movetype = MOVETYPE_TOSS;
		vscale = 0.5;
	}
	else
	{
		self->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, self->velocity);
	ClipGibVelocity(self);

	self->avelocity[YAW] = crandom() * 600;

	self->think = G_FreeEdict;
	self->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(self);
}

void
ThrowClientHead(edict_t *self, int damage)
{
	vec3_t vd;
	char *gibname;

	if (!self)
	{
		return;
	}

	if (randk() & 1)
	{
		gibname = "models/objects/gibs/head2/tris.md2";
		self->s.skinnum = 1; /* second skin is player */
	}
	else
	{
		gibname = "models/objects/gibs/skull/tris.md2";
		self->s.skinnum = 0;
	}

	self->s.origin[2] += 32;
	self->s.frame = 0;
	gi.setmodel(self, gibname);
	VectorSet(self->mins, -16, -16, 0);
	VectorSet(self->maxs, 16, 16, 16);

	self->takedamage = DAMAGE_NO;
	self->solid = SOLID_BBOX;
	self->s.effects = EF_GIB;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;

	// The entity still has the monsters clipmaks.
	// Reset it to MASK_SHOT to be on the save side.
	// (MASK_SHOT is used by xatrix)
	self->clipmask = MASK_SHOT;

	self->movetype = MOVETYPE_BOUNCE;
	VelocityForDamage(damage, vd);
	VectorAdd(self->velocity, vd, self->velocity);

	if (self->client) /* bodies in the queue don't have a client anymore */
	{
		self->client->anim_end = self->s.frame;
	}
	else
	{
		self->think = NULL;
		self->nextthink = 0;
	}

	gi.linkentity(self);
}

/* ===================================================== */

void
debris_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
		int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

void
ThrowDebris(edict_t *self, char *modelname, float speed, vec3_t origin)
{
	edict_t *chunk;
	vec3_t v;

	if (!self || !modelname)
	{
		return;
	}

	if (debristhisframe >= MAX_DEBRIS)
	{
		return;
	}

	chunk = G_SpawnOptional();

	if (!chunk)
	{
		return;
	}

	debristhisframe++;

	VectorCopy(origin, chunk->s.origin);
	gi.setmodel(chunk, modelname);
	v[0] = 100 * crandom();
	v[1] = 100 * crandom();
	v[2] = 100 + 100 * crandom();
	VectorMA(self->velocity, speed, v, chunk->velocity);
	chunk->movetype = MOVETYPE_BOUNCE;
	chunk->solid = SOLID_NOT;
	chunk->avelocity[0] = random() * 600;
	chunk->avelocity[1] = random() * 600;
	chunk->avelocity[2] = random() * 600;
	chunk->think = G_FreeEdict;
	chunk->nextthink = level.time + 5 + random() * 5;
	chunk->s.frame = 0;
	chunk->flags = 0;
	chunk->classname = "debris";
	chunk->takedamage = DAMAGE_YES;
	chunk->die = debris_die;
	chunk->health = 250;
	gi.linkentity(chunk);
}

void
BecomeExplosion1(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* flags are important */
	if (strcmp(self->classname, "item_flag_team1") == 0)
	{
		CTFResetFlag(CTF_TEAM1); /* this will free self! */
		gi.bprintf(PRINT_HIGH, "The %s flag has returned!\n",
				CTFTeamName(CTF_TEAM1));
		return;
	}

	if (strcmp(self->classname, "item_flag_team2") == 0)
	{
		CTFResetFlag(CTF_TEAM2); /* this will free self! */
		gi.bprintf(PRINT_HIGH, "The %s flag has returned!\n",
				CTFTeamName(CTF_TEAM2));
		return;
	}

	gi.CreateEffect(NULL, FX_EXPLOSION1, 0, self->s.origin, NULL);

	G_FreeEdict(self);
}

static void
BecomeExplosion2(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.CreateEffect(NULL, FX_EXPLOSION2, 0, self->s.origin, NULL);

	G_FreeEdict(self);
}

/* ===================================================== */

/*
 * QUAKED path_corner (.5 .3 0) (-8 -8 -8) (8 8 8) TELEPORT
 *
 * Target: next path corner
 * Pathtarget: gets used when an entity that has
 *  this path_corner targeted touches it
 */
void
path_corner_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	vec3_t v;
	edict_t *next;

	if (!self || !other)
	{
		return;
	}

	if (other->movetarget != self)
	{
		return;
	}

	if (other->enemy)
	{
		return;
	}

	if (self->pathtarget)
	{
		const char *savetarget;

		savetarget = self->target;
		self->target = self->pathtarget;
		G_UseTargets(self, other);
		self->target = savetarget;
	}

	if (self->target)
	{
		next = G_PickTarget(self->target);
	}
	else
	{
		next = NULL;
	}

	if ((next) && (next->spawnflags & SPAWNFLAG_MONSTER_AMBUSH))
	{
		VectorCopy(next->s.origin, v);
		v[2] += next->mins[2];
		v[2] -= other->mins[2];
		VectorCopy(v, other->s.origin);
		next = G_PickTarget(next->target);
	}

	other->goalentity = other->movetarget = next;

	if (self->wait)
	{
		other->monsterinfo.pausetime = level.time + self->wait;
		G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
		return;
	}

	if (!other->movetarget)
	{
		other->monsterinfo.pausetime = level.time + 100000000;
		G_QPostMessage(self, MSG_STAND, PRI_DIRECTIVE, NULL);
	}
	else
	{
		VectorSubtract(other->goalentity->s.origin, other->s.origin, v);
		other->ideal_yaw = vectoyaw(v);
	}
}

void
SP_path_corner(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->targetname)
	{
		gi.dprintf("path_corner with no targetname at %s\n",
				vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	if (st.noise)
		self->moveinfo.sound_middle = gi.soundindex(st.noise);

	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
	self->touch = path_corner_touch;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);
	self->svflags |= SVF_NOCLIENT;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED point_combat (0.5 0.3 0) (-8 -8 -8) (8 8 8) Hold
 *
 * Makes this the target of a monster and it will head here
 * when first activated before going after the activator.  If
 * hold is selected, it will stay here.
 */
void
point_combat_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	edict_t *activator;

	if (!self || !other)
	{
		return;
	}

	if (other->movetarget != self)
	{
		return;
	}

	if (self->target)
	{
		other->target = self->target;
		other->goalentity = other->movetarget = G_PickTarget(other->target);

		if (other->goalentity)
		{
			vec3_t v;

			VectorSubtract(other->goalentity->s.origin, other->s.origin, v);
			other->ideal_yaw = vectoyaw(v);
		}
		else
		{
			gi.dprintf("%s at %s target %s does not exist\n",
					self->classname,
					vtos(self->s.origin),
					self->target);

			other->movetarget = self;
		}

		self->target = NULL;
	}
	else if ((self->spawnflags & SPAWNFLAG_POINT_COMBAT_HOLD) && !(other->flags & (FL_SWIM | FL_FLY)))
	{
		//HOLD
		other->spawnflags |= MSF_FIXED;//stay here forever now
		G_QPostMessage(other, MSG_STAND, PRI_DIRECTIVE, NULL);
	}

	if (other->movetarget == self)
	{
		other->target = NULL;
		other->movetarget = NULL;
		other->goalentity = other->enemy;
		other->monsterinfo.aiflags &= ~AI_COMBAT_POINT;
	}

	if (self->pathtarget)
	{
		const char *savetarget;

		savetarget = self->target;
		self->target = self->pathtarget;

		if (other->enemy && other->enemy->client)
		{
			activator = other->enemy;
		}
		else if (other->oldenemy && other->oldenemy->client)
		{
			activator = other->oldenemy;
		}
		else if (other->activator && other->activator->client)
		{
			activator = other->activator;
		}
		else
		{
			activator = other;
		}

		G_UseTargets(self, activator);
		self->target = savetarget;
	}
}

void
SP_point_combat(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	self->solid = SOLID_TRIGGER;
	self->touch = point_combat_touch;
	VectorSet(self->mins, -8, -8, -16);
	VectorSet(self->maxs, 8, 8, 16);
	self->svflags = SVF_NOCLIENT;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED viewthing (0 .5 .8) (-8 -8 -8) (8 8 8)
 *
 * Just for the debugging level.  Don't use
 */
void
viewthing_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->s.frame = (ent->s.frame + 1) % 7;
	ent->nextthink = level.time + FRAMETIME;

	if (ent->spawnflags)
	{
		if (ent->s.frame == 0)
		{
			ent->spawnflags = (ent->spawnflags + 1) % 4 + 1;
		}
	}
}

void
SP_viewthing(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.dprintf("viewthing spawned\n");

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.renderfx = RF_FRAMELERP;
	VectorSet(ent->mins, -16, -16, -24);
	VectorSet(ent->maxs, 16, 16, 32);
	ent->s.modelindex = gi.modelindex("models/objects/banner/tris.md2");
	gi.linkentity(ent);
	ent->nextthink = level.time + 0.5;
	ent->think = viewthing_think;
	return;
}

/* ===================================================== */

/*
 * QUAKED info_null (0 0.5 0) (-4 -4 -4) (4 4 4)
 *
 * Used as a positional target for spotlights, etc.
 */
void
SP_info_null(edict_t *self)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

/*
 * QUAKED info_notnull (0 0.5 0) (-4 -4 -4) (4 4 4)
 *
 * Used as a positional target for lighting.
 */
void
SP_info_notnull(edict_t *self)
{
	if (!self)
	{
		return;
	}

	VectorCopy(self->s.origin, self->absmin);
	VectorCopy(self->s.origin, self->absmax);

	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
}

#define SPAWNFLAG_LIGHT_START_OFF 1
#define SPAWNFLAG_LIGHT_ALLOW_IN_DM 2
#define START_OFF SPAWNFLAG_LIGHT_START_OFF
#define LIGHT_ALLOW_IN_DM SPAWNFLAG_LIGHT_ALLOW_IN_DM

/*
 * QUAKED light (0 1 0) (-8 -8 -8) (8 8 8) START_OFF
 *
 * Non-displayed light.
 * Default light value is 300.
 * Default style is 0.
 * If targeted, will toggle between on and off.
 * Default _cone value is 10 (used to set size of light for spotlights)
 */
void
light_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
	{
		gi.configstring(CS_LIGHTS + self->style, self->style_on);
		self->spawnflags &= ~SPAWNFLAG_LIGHT_START_OFF;
	}
	else
	{
		gi.configstring(CS_LIGHTS + self->style, self->style_off);
		self->spawnflags |= SPAWNFLAG_LIGHT_START_OFF;
	}
}

/* -------------------------------------------------------------------------
 * Shadow / dynamic light support
 * ------------------------------------------------------------------------- */

typedef struct
{
	int entity_number;
	shadow_light_data_t shadowlight;
} shadow_light_info_t;

static shadow_light_info_t shadowlightinfo[MAX_SHADOW_LIGHTS];

static void
setup_dynamic_light(edict_t *self)
{
	if (st.sl_radius > 0 && level.shadow_light_count < MAX_SHADOW_LIGHTS)
	{
		shadow_light_info_t *shadowlight;

		shadowlight = &shadowlightinfo[level.shadow_light_count];

		self->s.renderfx = RF_CASTSHADOW;
		self->itemtarget = st.sl_lightstyletarget;

		shadowlight->entity_number = self->s.number;
		/* copy spawn data into our shadowlightinfo entry */
		shadowlight->shadowlight.radius = st.sl_radius;
		shadowlight->shadowlight.resolution = st.sl_resolution;
		shadowlight->shadowlight.intensity = st.sl_intensity;
		shadowlight->shadowlight.fade_start = st.sl_fade_start;
		shadowlight->shadowlight.fade_end = st.sl_fade_end;
		shadowlight->shadowlight.lightstyle = st.sl_lightstyle;
		shadowlight->shadowlight.coneangle = st.sl_coneangle;
		VectorClear(shadowlight->shadowlight.conedirection);

		level.shadow_light_count++;

		VectorClear(self->mins);
		VectorClear(self->maxs);

		gi.linkentity(self);
	}
}

void
SP_light(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* no targeted lights in deathmatch, because they cause global messages */
	if ((!self->targetname ||
		(deathmatch->value && !(self->spawnflags & SPAWNFLAG_LIGHT_ALLOW_IN_DM))) &&
		st.sl_radius == 0)
	{
		G_FreeEdict(self);
		return;
	}

	if (self->style >= 32)
	{
		self->use = light_use;

		if (!self->style_on || !*self->style_on)
		{
			self->style_on = "m";
		}
		else if (*self->style_on >= '0' && *self->style_on <= '9')
		{
			int style_on = atoi(self->style_on);

			if (style_on < MAX_LIGHTSTYLES)
			{
				self->style_on = gi.GetConfigString(CS_LIGHTS + style_on);
			}
		}

		if (!self->style_off || !*self->style_off)
		{
			self->style_off = "a";
		}
		else if (*self->style_off >= '0' && *self->style_off <= '9')
		{
			int style_off = atoi(self->style_off);

			if (style_off < MAX_LIGHTSTYLES)
			{
				self->style_off = gi.GetConfigString(CS_LIGHTS + style_off);
			}
		}

		if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
		{
			gi.configstring(CS_LIGHTS + self->style, self->style_off);
		}
		else
		{
			gi.configstring(CS_LIGHTS + self->style, self->style_on);
		}
	}

	setup_dynamic_light(self);
}

void
setup_shadow_lights(void)
{
	int i;

	for (i = 0; i < level.shadow_light_count; ++i)
	{
		edict_t *self = &g_edicts[shadowlightinfo[i].entity_number];

		shadowlightinfo[i].shadowlight.lighttype = SHADOW_LIGHT_POINT;
		VectorClear(shadowlightinfo[i].shadowlight.conedirection);

		if (self->target)
		{
			edict_t *target = G_Find(NULL, FOFS(targetname), self->target);
			if (target)
			{
				vec3_t dir;

				VectorSubtract(target->s.origin, self->s.origin, dir);
				VectorNormalize(dir);
				VectorCopy(dir, shadowlightinfo[i].shadowlight.conedirection);
				shadowlightinfo[i].shadowlight.lighttype = SHADOW_LIGHT_CONE;
			}
		}

		if (self->itemtarget)
		{
			const edict_t *target = G_Find(NULL, FOFS(targetname), self->itemtarget);
			if (target)
			{
				shadowlightinfo[i].shadowlight.lightstyle = target->style;
			}
		}

		gi.configstring(CS_SHADOWLIGHTS + i, va("%d;%d;%.3f;%d;%.3f;%.3f;%.3f;%d;%.3f;%.3f;%.3f;%.3f",
			self->s.number,
			(int)shadowlightinfo[i].shadowlight.lighttype,
			shadowlightinfo[i].shadowlight.radius,
			shadowlightinfo[i].shadowlight.resolution,
			shadowlightinfo[i].shadowlight.intensity,
			shadowlightinfo[i].shadowlight.fade_start,
			shadowlightinfo[i].shadowlight.fade_end,
			shadowlightinfo[i].shadowlight.lightstyle,
			shadowlightinfo[i].shadowlight.coneangle,
			shadowlightinfo[i].shadowlight.conedirection[0],
			shadowlightinfo[i].shadowlight.conedirection[1],
			shadowlightinfo[i].shadowlight.conedirection[2]));
	}
}

static double
ParseShadowLight(const char **line)
{
	const char *end_line;
	char token[64];
	size_t len;

	/* entity number */
	end_line = strchr(*line, ';');
	if (!end_line)
	{
		return 0;
	}

	len = Q_min(end_line - *line, sizeof(token) - 1);
	strncpy(token, *line, len);
	token[len] = 0;
	*line = end_line + 1;
	return strtod(token, (char **)NULL);
}

void
G_LoadShadowLights(void)
{
	size_t i;

	for (i = 0; i < level.shadow_light_count; i++)
	{
		const char *s;

		s = gi.GetConfigString(CS_SHADOWLIGHTS + i);
		if (!s || !*s)
		{
			continue;
		}

		shadowlightinfo[i].entity_number = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.lighttype = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.radius = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.resolution = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.intensity = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.fade_start = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.fade_end = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.lightstyle = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.coneangle = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[0] = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[1] = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[2] = ParseShadowLight(&s);
	}
}

void
dynamic_light_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->svflags ^= SVF_NOCLIENT;
}

/*
 * QUAKED dynamic_light (1 0.5 0) (-8 -8 -8) (8 8 8) START_OFF
 *
 * Dynamic KEX light
 */
void
SP_dynamic_light(edict_t *self)
{
	setup_dynamic_light(self);

	if (self->targetname)
	{
		self->use = dynamic_light_use;
	}

	if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
	{
		self->svflags ^= SVF_NOCLIENT;
	}
}


/* ===================================================== */

/*
 * QUAKED func_wall (0 .5 .8) ? TRIGGER_SPAWN TOGGLE START_ON ANIMATED ANIMATED_FAST
 * This is just a solid wall if not inhibited
 *
 * TRIGGER_SPAWN	the wall will not be present until triggered
 *                  it will then blink in to existance; it will
 *                  kill anything that was in its way
 *
 * TOGGLE			only valid for TRIGGER_SPAWN walls
 *                  this allows the wall to be turned on and off
 *
 * START_ON		only valid for TRIGGER_SPAWN walls
 *              the wall will initially be present
 */

void
func_wall_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->solid == SOLID_NOT)
	{
		self->solid = SOLID_BSP;
		self->svflags &= ~SVF_NOCLIENT;
		KillBox(self);
	}
	else
	{
		self->solid = SOLID_NOT;
		self->svflags |= SVF_NOCLIENT;
	}

	gi.linkentity(self);

	if (!(self->spawnflags & SPAWNFLAG_WALL_TOGGLE))
	{
		self->use = NULL;
	}
}

void
SP_func_wall(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);

	if (self->spawnflags & SPAWNFLAG_WALL_ANIMATED)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & SPAWNFLAG_WALL_ANIMATED_FAST)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	/* just a wall */
	if ((self->spawnflags & (SPAWNFLAG_WALL_TRIGGER_SPAWN | SPAWNFLAG_WALL_TOGGLE |
			SPAWNFLAG_WALL_START_ON)) == 0)
	{
		self->solid = SOLID_BSP;
		gi.linkentity(self);
		return;
	}

	/* it must be TRIGGER_SPAWN */
	if (!(self->spawnflags & SPAWNFLAG_WALL_TRIGGER_SPAWN))
	{
		self->spawnflags |= SPAWNFLAG_WALL_TRIGGER_SPAWN;
	}

	/* yell if the spawnflags are odd */
	if (self->spawnflags & SPAWNFLAG_WALL_START_ON)
	{
		if (!(self->spawnflags & SPAWNFLAG_WALL_TOGGLE))
		{
			gi.dprintf("%s START_ON without TOGGLE\n", self->classname);
			self->spawnflags |= SPAWNFLAG_WALL_TOGGLE;
		}
	}

	self->use = func_wall_use;

	if (self->spawnflags & SPAWNFLAG_WALL_START_ON)
	{
		self->solid = SOLID_BSP;
	}
	else
	{
		self->solid = SOLID_NOT;
		self->svflags |= SVF_NOCLIENT;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_animation (0 .5 .8) ? START_ON
 *
 * Similar to func_wall, but triggering it will toggle animation
 * state rather than going on/off.
 *
 * START_ON		will start in alterate animation
 */

#define SPAWNFLAG_ANIMATION_START_ON 1
#define START_ON SPAWNFLAG_ANIMATION_START_ON

void
func_animation_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->bmodel_anim.alternate = self->bmodel_anim.alternate ? false : true;
}

void
SP_func_animation(edict_t *self)
{
	if (!self->bmodel_anim.enabled)
	{
		gi.dprintf("%s: has no animation data\n", __func__);
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);
	self->solid = SOLID_BSP;

	self->use = func_animation_use;
	self->bmodel_anim.alternate = (self->spawnflags & SPAWNFLAG_ANIMATION_START_ON) ? true : false;

	if (self->bmodel_anim.alternate)
	{
		self->s.frame = self->bmodel_anim.alt_start;
	}
	else
	{
		self->s.frame = self->bmodel_anim.start;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_object (0 .5 .8) ? TRIGGER_SPAWN ANIMATED ANIMATED_FAST
 *
 * This is solid bmodel that will fall if it's support it removed.
 */

void
func_object_touch(edict_t *self, edict_t *other, const cplane_t *plane,
		const csurface_t *surf /* unused */)
{
	/* only squash thing we fall on top of */

	if (!self || !other || !plane)
	{
		return;
	}

	/* only squash thing we fall on top of */
	if (plane->normal[2] < 1.0)
	{
		return;
	}

	if (other->takedamage == DAMAGE_NO)
	{
		return;
	}

	T_Damage(other, self, self, vec3_origin, self->s.origin,
			vec3_origin, self->dmg, 1, DAMAGE_AVOID_ARMOR,MOD_DIED);
}

void
func_object_release(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_STEP;
	self->touch = func_object_touch;
}

void
func_object_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_BSP;
	self->svflags &= ~SVF_NOCLIENT;
	self->use = NULL;
	KillBox(self);
	func_object_release(self);
}

void
SP_func_object(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.setmodel(self, self->model);

	self->mins[0] += 1;
	self->mins[1] += 1;
	self->mins[2] += 1;
	self->maxs[0] -= 1;
	self->maxs[1] -= 1;
	self->maxs[2] -= 1;

	if (!self->dmg)
	{
		self->dmg = 100;
	}

	if (self->spawnflags == 0)
	{
		self->solid = SOLID_BSP;
		self->movetype = MOVETYPE_PUSH;
		self->think = func_object_release;
		self->nextthink = level.time + 2 * FRAMETIME;
	}
	else
	{
		self->solid = SOLID_NOT;
		self->movetype = MOVETYPE_PUSH;
		self->use = func_object_use;
		self->svflags |= SVF_NOCLIENT;
	}

	if (self->spawnflags & 2)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & 4)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	self->clipmask = MASK_MONSTERSOLID;

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_explosive (0 .5 .8) ? Trigger_Spawn ANIMATED ANIMATED_FAST INACTIVE
 *
 * Any brush that you want to explode or break apart.  If you want an
 * explosion, set dmg and it will do a radius explosion of that amount
 * at the center of the bursh.
 *
 * If targeted it will not be shootable.
 *
 * INACTIVE - specifies that the entity is not explodable until triggered. If you use this you must
 * target the entity you want to trigger it. This is the only entity approved to activate it.
 *
 * health defaults to 100.
 *
 * mass defaults to 75.  This determines how much debris is emitted when
 * it explodes.  You get one large chunk per 100 of mass (up to 8) and
 * one small chunk per 25 of mass (up to 16).  So 800 gives the most.
 */
void
func_explosive_explode(edict_t *self, edict_t *inflictor, edict_t *attacker,
		int damage /* unused */, const vec3_t point /* unused */)
{
	vec3_t origin;
	vec3_t chunkorigin;
	vec3_t size;
	int count;
	int mass;
	edict_t *master;

	if (!self || !inflictor || !attacker)
	{
		return;
	}

	/* bmodel origins are (0 0 0), we need to adjust that here */
	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	VectorCopy(origin, self->s.origin);

	self->takedamage = DAMAGE_NO;

	if (self->dmg)
	{
		T_RadiusDamage(self, attacker, self->dmg, NULL,
				self->dmg + 40, MOD_EXPLOSIVE);
	}

	VectorSubtract(self->s.origin, inflictor->s.origin, self->velocity);
	VectorNormalize(self->velocity);
	VectorScale(self->velocity, 150, self->velocity);

	/* start chunks towards the center */
	VectorScale(size, 0.5, size);

	mass = self->mass;

	if (!mass)
	{
		mass = 75;
	}

	/* big chunks */
	if (mass >= 100)
	{
		count = mass / 100;

		if (count > 8)
		{
			count = 8;
		}

		while (count--)
		{
			chunkorigin[0] = origin[0] + crandom() * size[0];
			chunkorigin[1] = origin[1] + crandom() * size[1];
			chunkorigin[2] = origin[2] + crandom() * size[2];
			ThrowDebris(self, "models/objects/debris1/tris.md2", 1, chunkorigin);
		}
	}

	/* small chunks */
	count = mass / 25;

	if (count > 16)
	{
		count = 16;
	}

	while (count--)
	{
		chunkorigin[0] = origin[0] + crandom() * size[0];
		chunkorigin[1] = origin[1] + crandom() * size[1];
		chunkorigin[2] = origin[2] + crandom() * size[2];
		ThrowDebris(self, "models/objects/debris2/tris.md2", 2, chunkorigin);
	}

	if (self->flags & FL_TEAMSLAVE)
	{
		master = self->teammaster;

		/* because mappers (other than jim (usually)) are stupid.... */
		while (master)
		{
			if (master->teamchain == self)
			{
				master->teamchain = self->teamchain;
				break;
			}

			master = master->teamchain;
		}
	}

	G_UseTargets(self, attacker);

	if (self->dmg)
	{
		BecomeExplosion1(self);
	}
	else
	{
		G_FreeEdict(self);
	}
}

void
func_explosive_use(edict_t *self, edict_t *other, edict_t *activator /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	func_explosive_explode(self, self, other, self->health, vec3_origin);
}

void
func_explosive_activate(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->use = func_explosive_use;

	if (!self->health)
	{
		self->health = 100;
	}

	self->die = func_explosive_explode;
	self->takedamage = DAMAGE_YES;
}

void
func_explosive_spawn(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_BSP;
	self->svflags &= ~SVF_NOCLIENT;
	self->use = NULL;
	KillBox(self);
	gi.linkentity(self);
}

void
SP_func_explosive(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_PUSH;

	gi.modelindex("models/objects/debris1/tris.md2");
	gi.modelindex("models/objects/debris2/tris.md2");

	gi.setmodel(self, self->model);

	if (self->spawnflags & 1)
	{
		self->svflags |= SVF_NOCLIENT;
		self->solid = SOLID_NOT;
		self->use = func_explosive_spawn;
	}
	else if (self->spawnflags & 8)
	{
		self->solid = SOLID_BSP;

		if (self->targetname)
		{
			self->use = func_explosive_activate;
		}
	}
	else
	{
		self->solid = SOLID_BSP;

		if (self->targetname)
		{
			self->use = func_explosive_use;
		}
	}

	if (self->spawnflags & 2)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & 4)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	if ((self->use != func_explosive_use) &&
		(self->use != func_explosive_activate))
	{
		if (!self->health)
		{
			self->health = 100;
		}

		self->die = func_explosive_explode;
		self->takedamage = DAMAGE_YES;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED misc_explobox (0 .5 .8) (-16 -16 0) (16 16 40)
 *
 * Large exploding box.  You can override its mass (100),
 * health (80), and dmg (150).
 */

void
barrel_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */, const csurface_t *surf /*unused */)
{
	float ratio;
	vec3_t v;

	if (!self || !other)
	{
		return;
	}

	if ((!other->groundentity) || (other->groundentity == self))
	{
		return;
	}

	ratio = (float)other->mass / (float)self->mass;
	VectorSubtract(self->s.origin, other->s.origin, v);
	M_walkmove(self, vectoyaw(v), 20 * ratio * FRAMETIME);
}

void
barrel_explode(edict_t *self)
{
	vec3_t loc;

	VectorCopy(self->s.origin, loc);
	AlertMonsters(self, self->owner, 3, false);

	self->fire_damage_time = level.time + 1.0;
	self->svflags |= SVF_ONFIRE;
	BecomeDebris(self);

	T_DamageRadiusFromLoc(loc, self->owner, self->owner, NULL, BARREL_EXPLODE_RADIUS,
					BARREL_EXPLODE_DMG_MAX, BARREL_EXPLODE_DMG_MIN,
					DAMAGE_NORMAL | DAMAGE_FIRE | DAMAGE_EXTRA_KNOCKBACK, MOD_BARREL);

	// Start the explosion
	gi.CreateEffect(NULL, FX_BARREL_EXPLODE, CEF_BROADCAST, loc, "");

	G_SetToFree(self);}

void
barrel_delay(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
		int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self || !attacker)
	{
		return;
	}

	self->takedamage = DAMAGE_NO;
	self->nextthink = level.time + 2 * FRAMETIME;
	self->think = barrel_explode;
	self->activator = attacker;
}

void
barrel_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* the think needs to be first since later stuff may override. */
	self->think = barrel_think;
	self->nextthink = level.time + FRAMETIME;

	M_CatagorizePosition(self);
	self->flags |= FL_IMMUNE_SLIME;
	self->air_finished = level.time + 100;
	M_WorldEffects(self);
}

void
barrel_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	M_droptofloor(self);
	self->think = barrel_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_explobox(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(self);
		return;
	}

	gi.modelindex("models/objects/debris1/tris.md2");
	gi.modelindex("models/objects/debris2/tris.md2");
	gi.modelindex("models/objects/debris3/tris.md2");

	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_STEP;

	self->model = "models/objects/barrels/tris.md2";
	self->s.modelindex = gi.modelindex(self->model);
	VectorSet(self->mins, -16, -16, 0);
	VectorSet(self->maxs, 16, 16, 40);

	if (!self->mass)
	{
		self->mass = 400;
	}

	if (!self->health)
	{
		self->health = 10;
	}

	if (!self->dmg)
	{
		self->dmg = 150;
	}

	self->die = barrel_delay;
	self->takedamage = DAMAGE_YES;
	self->monsterinfo.aiflags = AI_NOSTEP;

	self->touch = barrel_touch;
	self->think = barrel_start;
	self->nextthink = level.time + 2 * FRAMETIME;

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED misc_blackhole (1 .5 0) (-8 -8 -8) (8 8 8)
 */
void
misc_blackhole_use(edict_t *ent, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!ent)
	{
		return;
	}

	G_FreeEdict(ent);
}

void
misc_blackhole_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 19)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 0;
		self->nextthink = level.time + FRAMETIME;
	}
}

void misc_blackhole_transparent (edict_t *ent)
{
	ent->s.renderfx = RF_TRANSLUCENT|RF_NOSHADOW;
	ent->prethink = NULL;
	gi.linkentity(ent);
}

void
SP_misc_blackhole(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_NOT;
	VectorSet(ent->mins, -64, -64, 0);
	VectorSet(ent->maxs, 64, 64, 8);
	ent->s.modelindex = gi.modelindex("models/objects/black/tris.md2");
	ent->s.renderfx = RF_TRANSLUCENT;
	ent->use = misc_blackhole_use;
	ent->think = misc_blackhole_think;
	ent->prethink = misc_blackhole_transparent;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_eastertank (1 .5 0) (-32 -32 -16) (32 32 32)
 */
void
misc_eastertank_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 293)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 254;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_eastertank(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, -16);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/tank/tris.md2");
	ent->s.frame = 254;
	ent->think = misc_eastertank_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_easterchick (1 .5 0) (-32 -32 0) (32 32 32)
 */
void
misc_easterchick_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 247)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 208;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_easterchick(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, 0);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/bitch/tris.md2");
	ent->s.frame = 208;
	ent->think = misc_easterchick_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_easterchick2 (1 .5 0) (-32 -32 0) (32 32 32)
 */
void
misc_easterchick2_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 287)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 248;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_easterchick2(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, 0);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/bitch/tris.md2");
	ent->s.frame = 248;
	ent->think = misc_easterchick2_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED monster_commander_body (1 .5 0) (-32 -32 0) (32 32 48)
 *
 * Not really a monster, this is the Tank Commander's decapitated body.
 * There should be a item_commander_head that has this as it's target.
 */
void
commander_body_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 24)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->nextthink = 0;
	}

	if (self->s.frame == 22)
	{
		gi.sound(self, CHAN_BODY, gi.soundindex(
						"tank/thud.wav"), 1, ATTN_NORM, 0);
	}
}

void
commander_body_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->think = commander_body_think;
	self->nextthink = level.time + FRAMETIME;
	gi.sound(self, CHAN_BODY, gi.soundindex("tank/pain.wav"), 1, ATTN_NORM, 0);
}

void
commander_body_drop(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_TOSS;
	self->s.origin[2] += 2;
}

void
commander_body_die(edict_t *self, edict_t *inflictor /* unused */,
		edict_t *attacker /* unused */, int damage, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	/* check for gib */
	if (self->health <= self->gib_health)
	{
		int n;

		gi.sound(self, CHAN_BODY, gi.soundindex("tank/pain.wav"), 1, ATTN_NORM, 0);

		ThrowGib(self, NULL, damage, GIB_ORGANIC);

		for (n = 0; n < 4; n++)
		{
			ThrowGib(self, NULL, damage, GIB_METALLIC);
		}

		ThrowGib(self, "models/objects/gibs/chest/tris.md2", damage, GIB_ORGANIC);
		ThrowHead(self, NULL, damage, GIB_METALLIC);
		self->deadflag = DEAD_DEAD;

		return;
	}
}

void
SP_monster_commander_body(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	self->model = "models/monsters/commandr/tris.md2";
	self->s.modelindex = gi.modelindex(self->model);
	VectorSet(self->mins, -32, -32, 0);
	VectorSet(self->maxs, 32, 32, 48);
	self->use = commander_body_use;
	self->takedamage = DAMAGE_YES;
	self->s.renderfx |= RF_FRAMELERP;

	if (g_commanderbody_nogod->value)
	{
		self->deadflag = DEAD_DEAD;
		self->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
		self->die = commander_body_die;
	}
	else
	{
		self->flags = FL_GODMODE;
	}

	gi.linkentity(self);

	gi.soundindex("tank/thud.wav");
	gi.soundindex("tank/pain.wav");

	self->think = commander_body_drop;
	self->nextthink = level.time + 5 * FRAMETIME;
}

/* ===================================================== */

/*
 * QUAKED misc_banner (1 .5 0) (-4 -4 -4) (4 4 4)
 *
 * The origin is the bottom of the banner.
 * The banner is 128 tall.
 */
void
misc_banner_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->s.frame = (ent->s.frame + 1) % 16;
	ent->nextthink = level.time + FRAMETIME;
}

void
SP_misc_banner(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/objects/banner/tris.md2");
	ent->s.frame = randk() % 16;
	gi.linkentity(ent);

	ent->think = misc_banner_think;
	ent->nextthink = level.time + FRAMETIME;
}

/* ===================================================== */

/*
 * QUAKED misc_deadsoldier (1 .5 0) (-16 -16 0) (16 16 16) ON_BACK ON_STOMACH BACK_DECAP FETAL_POS SIT_DECAP IMPALED
 *
 * This is the dead player model. Comes in 6 exciting different poses!
 */
void
misc_deadsoldier_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
		int damage, const vec3_t point /* unused */)
{
	int n;

	if (!self)
	{
		return;
	}

	if (self->health > -80)
	{
		return;
	}

	gi.sound(self, CHAN_BODY, gi.soundindex(
		"misc/udeath.wav"), 1, ATTN_NORM, 0);

	for (n = 0; n < 4; n++)
	{
		ThrowGib(self, NULL, damage, GIB_ORGANIC);
	}

	ThrowHead(self, NULL, damage, GIB_ORGANIC);
}

void
SP_misc_deadsoldier(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(ent);
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex = gi.modelindex("models/deadbods/dude/tris.md2");

	/* Defaults to frame 0 */
	if (ent->spawnflags & 2)
	{
		ent->s.frame = 1;
	}
	else if (ent->spawnflags & 4)
	{
		ent->s.frame = 2;
	}
	else if (ent->spawnflags & 8)
	{
		ent->s.frame = 3;
	}
	else if (ent->spawnflags & 16)
	{
		ent->s.frame = 4;
	}
	else if (ent->spawnflags & 32)
	{
		ent->s.frame = 5;
	}
	else
	{
		ent->s.frame = 0;
	}

	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 16);
	ent->deadflag = DEAD_DEAD;
	ent->takedamage = DAMAGE_YES;
	ent->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
	ent->die = misc_deadsoldier_die;
	ent->monsterinfo.aiflags |= AI_GOOD_GUY;

	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_viper (1 .5 0) (-16 -16 0) (16 16 32)
 *
 * This is the Viper for the flyby bombing.
 * It is trigger_spawned, so you must have something use it for it to show up.
 * There must be a path for it to follow once it is activated.
 *
 * "speed"		How fast the Viper should fly
 */

extern void train_use(edict_t *self, edict_t *other, edict_t *activator);
extern void func_train_find(edict_t *self);

void
misc_viper_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self || !other || !activator)
	{
		return;
	}

	self->svflags &= ~SVF_NOCLIENT;
	self->use = train_use;
	train_use(self, other, activator);
}

void
SP_misc_viper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/viper/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_viper_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed =
													ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_crashviper (1 .5 0) (-176 -120 -24) (176 120 72)
 * This is a large viper about to crash
 */
void
SP_misc_crashviper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/bigviper/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_viper_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed = ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_bigviper (1 .5 0) (-176 -120 -24) (176 120 72)
 *
 * This is a large stationary viper as seen in Paul's intro
 */
void
SP_misc_bigviper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -176, -120, -24);
	VectorSet(ent->maxs, 176, 120, 72);
	ent->s.modelindex = gi.modelindex("models/ships/bigviper/tris.md2");
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_viper_bomb (1 0 0) (-8 -8 -8) (8 8 8)
 *
 * "dmg"	how much boom should the bomb make?
 */
void
misc_viper_bomb_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	G_UseTargets(self, self->activator);

	self->s.origin[2] = self->absmin[2] + 1;
	T_RadiusDamage(self, self, self->dmg, NULL, self->dmg + 40, MOD_BOMB);
	BecomeExplosion2(self);
}

void
misc_viper_bomb_prethink(edict_t *self)
{
	vec3_t v;
	float diff;

	if (!self)
	{
		return;
	}

	self->groundentity = NULL;

	diff = self->timestamp - level.time;

	if (diff < -1.0)
	{
		diff = -1.0;
	}

	VectorScale(self->moveinfo.dir, 1.0 + diff, v);
	v[2] = diff;

	diff = self->s.angles[ROLL];
	vectoangles(v, self->s.angles);
	self->s.angles[ROLL] = diff + 10;
}

void
misc_viper_bomb_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	edict_t *viper;

	if (!self || !activator)
	{
		return;
	}

	self->solid = SOLID_BBOX;
	self->svflags &= ~SVF_NOCLIENT;
	self->s.effects |= EF_ROCKET;
	self->use = NULL;
	self->movetype = MOVETYPE_TOSS;
	self->prethink = misc_viper_bomb_prethink;
	self->touch = misc_viper_bomb_touch;
	self->activator = activator;

	viper = G_Find(NULL, FOFS(classname), "misc_viper");
	VectorScale(viper->moveinfo.dir, viper->moveinfo.speed, self->velocity);

	self->timestamp = level.time;
	VectorCopy(viper->moveinfo.dir, self->moveinfo.dir);
}

void
SP_misc_viper_bomb(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);

	self->s.modelindex = gi.modelindex("models/objects/bomb/tris.md2");

	if (!self->dmg)
	{
		self->dmg = 1000;
	}

	self->use = misc_viper_bomb_use;
	self->svflags |= SVF_NOCLIENT;

	gi.linkentity(self);
}

/*
 * QUAKED misc_viper_missile (1 0 0) (-8 -8 -8) (8 8 8)
 * "dmg"	how much boom should the bomb make? the default value is 250
 */

void
misc_viper_missile_use(edict_t *self, edict_t *other, edict_t *activator)
{
	vec3_t forward, right, up;
	vec3_t start, dir;
	vec3_t vec;

	if (!self)
	{
		return;
	}

	AngleVectors(self->s.angles, forward, right, up);

	self->enemy = G_Find(NULL, FOFS(targetname), self->target);

	VectorCopy(self->enemy->s.origin, vec);

	VectorCopy(self->s.origin, start);
	VectorSubtract(vec, start, dir);
	VectorNormalize(dir);

	monster_fire_rocket(self, start, dir, self->dmg, 500, MZ2_CHICK_ROCKET_1);

	self->nextthink = level.time + 0.1;
	self->think = G_FreeEdict;
}

void
SP_misc_viper_missile(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);

	if (!self->dmg)
	{
		self->dmg = 250;
	}

	self->s.modelindex = gi.modelindex("models/objects/bomb/tris.md2");

	self->use = misc_viper_missile_use;
	self->svflags |= SVF_NOCLIENT;

	gi.linkentity(self);
}

/*
 * QUAKED misc_strogg_ship (1 .5 0) (-16 -16 0) (16 16 32)
 *
 * This is a Storgg ship for the flybys.
 * It is trigger_spawned, so you must have something use it for it to show up.
 * There must be a path for it to follow once it is activated.
 *
 * "speed"		How fast it should fly
 */

extern void train_use(edict_t *self, edict_t *other, edict_t *activator);
extern void func_train_find(edict_t *self);

void
misc_strogg_ship_use(edict_t *self, edict_t *other /* other */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	self->svflags &= ~SVF_NOCLIENT;
	self->use = train_use;
	train_use(self, other, activator);
}

void
SP_misc_strogg_ship(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
				vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/strogg1/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_strogg_ship_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel =
		ent->moveinfo.speed = ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_transport (1 0 0) (-8 -8 -8) (8 8 8) TRIGGER_SPAWN
 * Maxx's transport at end of game
 */
void
SP_misc_transport(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
				vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/objects/ship/tris.md2");

	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_strogg_ship_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed = ent->speed;

	if (!(ent->spawnflags & SPAWNFLAG_TRAIN_START_ON))
	{
		ent->spawnflags |= SPAWNFLAG_TRAIN_START_ON;
	}

	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_satellite_dish (1 .5 0) (-64 -64 0) (64 64 128)
 */
void
misc_satellite_dish_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.frame++;

	if (self->s.frame < 38)
	{
		self->nextthink = level.time + FRAMETIME;
	}
}

void
misc_satellite_dish_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->s.frame = 0;
	self->think = misc_satellite_dish_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_satellite_dish(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -64, -64, 0);
	VectorSet(ent->maxs, 64, 64, 128);
	ent->s.modelindex = gi.modelindex("models/objects/satellite/tris.md2");
	ent->use = misc_satellite_dish_use;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED light_mine1 (0 1 0) (-2 -2 -12) (2 2 12)
 */
void
SP_light_mine1(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex =
		gi.modelindex("models/objects/minelite/light1/tris.md2");
	gi.linkentity(ent);
}

/*
 * QUAKED light_mine2 (0 1 0) (-2 -2 -12) (2 2 12)
 */
void
SP_light_mine2(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex =
		gi.modelindex("models/objects/minelite/light2/tris.md2");
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_gib_arm (1 0 0) (-8 -8 -8) (8 8 8)
 *
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_arm(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/arm/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_gib_leg (1 0 0) (-8 -8 -8) (8 8 8)
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_leg(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/leg/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_gib_head (1 0 0) (-8 -8 -8) (8 8 8)
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_head(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/head/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED target_character (0 0 1) ?
 *
 * used with target_string (must be on same "team")
 * "count" is position in the string (starts at 1)
 */
#define TARGET_CHAR_DASH 10
#define TARGET_CHAR_COLON 11
#define TARGET_CHAR_BLANK 12

static int
_target_character_getframe(char c)
{
	if ((c >= '0') && (c <= '9'))
	{
		return c - '0';
	}

	if (c == '-')
	{
		return TARGET_CHAR_DASH;
	}

	if (c == ':')
	{
		return TARGET_CHAR_COLON;
	}

	return TARGET_CHAR_BLANK;
}

void
SP_target_character(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);
	self->solid = SOLID_BSP;
	self->s.frame = TARGET_CHAR_BLANK;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED target_string (0 0 1) (-8 -8 -8) (8 8 8)
 */
static void
_target_string_apply(edict_t *tm, const char *str)
{
	edict_t *e;
	size_t l;

	l = str ? strlen(str) : 0;

	for (e = tm; e && e->inuse; e = e->teamchain)
	{
		if (e->count > 0)
		{
			size_t n;

			n = e->count - 1;
			e->s.frame = _target_character_getframe((n < l) ? str[n] : ' ');
		}
	}
}

void
target_string_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	_target_string_apply(self->teammaster, self->message);
}

void
SP_target_string(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->message)
	{
		self->message = "";
	}

	self->use = target_string_use;
}

/* ===================================================== */

/*
 * QUAKED func_clock (0 0 1) (-8 -8 -8) (8 8 8) TIMER_UP TIMER_DOWN START_OFF MULTI_USE
 *
 * target a target_string with this
 *
 * The default is to be a time of day clock
 *
 * TIMER_UP and TIMER_DOWN run for "count" seconds and the fire "pathtarget"
 * If START_OFF, this entity must be used before it starts
 *
 * "style"	0 "xx"
 *          1 "xx:xx"
 *          2 "xx:xx:xx"
 */
#define FUNC_CLOCK_SF_UP 1
#define FUNC_CLOCK_SF_DOWN 2
#define FUNC_CLOCK_SF_OFF 4
#define FUNC_CLOCK_SF_MULUSE 8

#define CLOCK_TYPE_S 0
#define CLOCK_TYPE_MS 1
#define CLOCK_TYPE_HMS 2

#define CLOCK_MESSAGE_SIZE 16

static void
func_clock_reset(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->activator = NULL;

	if (self->spawnflags & FUNC_CLOCK_SF_UP)
	{
		self->health = 0;
	}
	else if (self->spawnflags & FUNC_CLOCK_SF_DOWN)
	{
		self->health = self->count;
	}
}

static void
func_clock_format_counter(int type, int t, char *str, size_t str_sz)
{
	if (!str || !str_sz)
	{
		return;
	}

	switch (type)
	{
		case CLOCK_TYPE_S:
			Com_sprintf(str, str_sz, "%2i", t);
			break;
		case CLOCK_TYPE_MS:
			Com_sprintf(str, str_sz, "%2i:%02i",
				t / 60, t % 60);
			break;
		case CLOCK_TYPE_HMS:
			Com_sprintf(str, str_sz, "%2i:%02i:%02i",
				t / 3600,
				(t - ((t / 3600) * 3600)) / 60,
				t % 60);
			break;
		default:
			*str = '\0';
	}
}

static void
func_clock_format_currtime(char *str, size_t str_sz)
{
	struct tm *ltime;
	time_t gmtime;

	if (!str || !str_sz)
	{
		return;
	}

	time(&gmtime);
	ltime = localtime(&gmtime);

	Com_sprintf(str, str_sz, "%2i:%02i:%02i",
		ltime->tm_hour, ltime->tm_min, ltime->tm_sec);
}

static qboolean
ent_is_target_string(const edict_t *e)
{
	return (e && e->inuse &&
		e->classname && strcmp(e->classname, "target_string") == 0) ? true : false;
}

static qboolean
_func_clock_check_strent(edict_t *self)
{
	if (ent_is_target_string(self->enemy))
	{
		return true;
	}

	self->enemy = G_Find(NULL, FOFS(targetname), self->target);

	if (!ent_is_target_string(self->enemy))
	{
		self->enemy = NULL;
		return false;
	}

	return true;
}

void
func_clock_think(edict_t *self)
{
	char str[CLOCK_MESSAGE_SIZE];

	if (!self)
	{
		return;
	}

	if (_func_clock_check_strent(self))
	{
		*str = '\0';

		if (self->spawnflags & (FUNC_CLOCK_SF_UP|FUNC_CLOCK_SF_DOWN))
		{
			func_clock_format_counter(self->style, self->health, str, sizeof(str));
		}
		else
		{
			func_clock_format_currtime(str, sizeof(str));
		}

		_target_string_apply(self->enemy->teammaster, str);
	}

	if (self->spawnflags & FUNC_CLOCK_SF_UP)
	{
		self->health++;
	}
	else if (self->spawnflags & FUNC_CLOCK_SF_DOWN)
	{
		self->health--;
	}

	if (((self->spawnflags & FUNC_CLOCK_SF_UP) && (self->health > self->count)) ||
		((self->spawnflags & FUNC_CLOCK_SF_DOWN) && (self->health < 0)))
	{
		if (self->pathtarget)
		{
			const char *savetarget;
			const char *savemessage;

			savetarget = self->target;
			savemessage = self->message;
			self->target = self->pathtarget;
			self->message = NULL;
			G_UseTargets(self, self->activator);
			self->target = savetarget;
			self->message = savemessage;
		}

		if (!(self->spawnflags & FUNC_CLOCK_SF_MULUSE))
		{
			self->think = G_FreeEdict;
			self->nextthink = level.time + 1;
			return;
		}

		func_clock_reset(self);

		if (self->spawnflags & FUNC_CLOCK_SF_OFF)
		{
			return;
		}
	}

	self->nextthink = level.time + 1;
}

void
func_clock_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	if (!self->think)
	{
		return;
	}

	if (!(self->spawnflags & FUNC_CLOCK_SF_MULUSE))
	{
		self->use = NULL;
	}

	if (self->activator)
	{
		return;
	}

	self->activator = activator;
	self->think(self);
}

void
SP_func_clock(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->target)
	{
		gi.dprintf("%s with no target at %s\n", self->classname,
				vtos(self->s.origin));

		G_FreeEdict(self);
		return;
	}

	if ((self->spawnflags & FUNC_CLOCK_SF_DOWN) &&
		(self->count <= 0))
	{
		gi.dprintf("%s with no count at %s\n", self->classname,
				vtos(self->s.origin));

		G_FreeEdict(self);
		return;
	}

	if ((self->spawnflags & FUNC_CLOCK_SF_UP) &&
		(self->count <= 0))
	{
		self->count = 3600;
	}

	func_clock_reset(self);

	self->think = func_clock_think;

	if (self->spawnflags & FUNC_CLOCK_SF_OFF)
	{
		self->use = func_clock_use;
	}
	else
	{
		self->nextthink = level.time + 1;
	}
}

/* ================================================================================= */

#define SPAWNFLAG_TELEPORTER_NO_SOUND 1
#define SPAWNFLAG_TELEPORTER_NO_TELEPORT_EFFECT 2

typedef struct DebrisSound
{
	char	*Name;
} DebrisSound_t;

static DebrisSound_t DebrisSound [NUM_MAT]=
{
	{"misc/breakstone.wav"},	// GIB_STONE
	{"misc/breakstone.wav"},	// GIB_GREYSTONE
	{"misc/tearcloth.wav"},	// GIB_CLOTH
	{"misc/metalbreak.wav"},	// GIB_METALLIC
	{"misc/fleshbreak.wav"},	// GIB_ORGANIC
	{"misc/potbreak.wav"},	// GIB_POTTERY
	{"misc/glassbreak2.wav"},	// GIB_GLASS
	{"misc/breakstone.wav"},	// GIB_LEAF	FIXME
	{"misc/breakwood.wav"},	// GIB_WOOD
	{"misc/breakstone.wav"},	// GIB_BROWNSTONE
	{"misc/bushbreak.wav"},	// GIB_NONE
	{NULL},					// GIB_INSECT
};

static void
SpawnDebris(edict_t *self, float size, vec3_t origin)
{
	byte		sizeb, magb;
	vec3_t		halfsize;
	float		mag;
	int			flags = 0;
	int			violence=VIOLENCE_DEFAULT;

	size /=10;
	sizeb = Clamp(size, 1.0, 255.0);
	VectorScale(self->size, 0.5, halfsize);
	mag = VectorLength(halfsize);
	magb = Clamp(mag, 1.0, 255.0);

	if (self->fire_damage_time > level.time || self->svflags&SVF_ONFIRE)
		flags |= CEF_FLAG6;

	if (self->gib == GIB_ORGANIC || self->gib == GIB_INSECT)
	{
		if (blood_level)
			violence = blood_level->value;

		if (violence < VIOLENCE_NORMAL)
		{
			size /= 10;
			sizeb = Clamp(size, 1.0, 255.0);
			gi.CreateEffect(NULL,
							FX_DEBRIS,
							flags, origin,
							"bbdb",
							sizeb,
							GIB_STONE,
							halfsize, magb);
		}
		else
		{
			if (violence > VIOLENCE_NORMAL)
			{
				sizeb *= (violence - VIOLENCE_NORMAL);
				if (sizeb > 255)
					sizeb = 255;
			}

			if (self->gib == GIB_INSECT)
				flags |= CEF_FLAG8;

			if (!Q_stricmp(self->classname, "monster_tcheckrik_male"))
				flags |= CEF_FLAG7;//use male insect skin on chunks

			gi.CreateEffect(NULL,
							FX_FLESH_DEBRIS,
							flags, origin,
							"bdb",
							sizeb,
							halfsize, magb);
		}
	}
	else
	{
		if (self->s.renderfx & RF_REFLECTION)
			flags |= CEF_FLAG8;

		gi.CreateEffect(NULL,
						FX_DEBRIS,
						flags, origin,
						"bbdb",
						sizeb,
						(byte)self->gib,
						halfsize, magb);
	}

	if (self->classID == CID_OBJECT)
		if (!strcmp(self->classname, "obj_larvabrokenegg") || !strcmp(self->classname, "obj_larvaegg"))
			self->gib = GIB_POTTERY;

	if (DebrisSound[self->gib].Name)
	{
		gi.sound(self, CHAN_VOICE,
			gi.soundindex(DebrisSound[self->gib].Name), 1, ATTN_NORM, 0);
	}
}

static void
BecomeDebris2(edict_t *self, float damage)
{
	float		size;
	int			violence=VIOLENCE_DEFAULT;

	if (blood_level)
		violence = blood_level->value;

	if (violence > VIOLENCE_BLOOD)
	{
		if (!(self->svflags & SVF_PARTS_GIBBED))
		{//haven't yet thrown parts
			if (self->monsterinfo.dismember)
			{//FIXME:have a generic GibParts effect that throws flesh and several body parts- much cheaper?
				int	i, num_limbs;

				num_limbs = irand(3, 10);

				if (violence > VIOLENCE_NORMAL)
					num_limbs *= (violence - VIOLENCE_NORMAL);

				for(i = 0; i < num_limbs; i++)
				{
					if (self->svflags&SVF_MONSTER)
						self->monsterinfo.dismember(self, flrand(80, 160), irand(hl_Head, hl_LegLowerRight) | hl_MeleeHit);
				}
				self->svflags |= SVF_PARTS_GIBBED;
				self->think = BecomeDebris;
				self->nextthink = level.time + 0.1;
				return;
			}
		}
	}
	// Set my message handler to the special message handler for dead entities.
	self->msgHandler=DeadMsgHandler;

	//What the hell is this???
	if (self->spawnflags & 4 && !(self->svflags&SVF_MONSTER))
	{   // Need to create an explosion effect for this
		if (self->owner)
		{
			T_DamageRadius(self, self->owner, self, 60.0,
						self->dmg, self->dmg/2, DAMAGE_NORMAL|DAMAGE_AVOID_ARMOR,MOD_DIED);
		}
		else
		{
			T_DamageRadius(self, self, self, 60.0,
						self->dmg, self->dmg/2, DAMAGE_NORMAL|DAMAGE_AVOID_ARMOR,MOD_DIED);
		}
	}

	// A zero mass is well and truly illegal!
	if (self->mass<0)
		gi.dprintf("ERROR: %s needs a mass to generate debris",self->classname);

	// Create a chunk-spitting client effect and remove me now that I've been chunked.

	// This only yields 4, 8, 12, or 16 chunks, generally seems to yield 16
	if (self->svflags&SVF_MONSTER && self->classID != CID_MOTHER)
	{
		size = VectorLength(self->size);
		size *= 100;
		assert(size >= 0);
	}
	else
	{
		if (Vec3IsZero(self->s.origin))
		{// Set this brush up as if it were an object so the debris will be thrown properly
		// If I'm a BModel (and therefore don't have an origin), calculate one to use instead and
		// slap that into my origin.
//			self->solid = SOLID_NOT;		// This causes the breakable brushes to generate a sound
			VectorMA(self->absmin,0.5,self->size,self->s.origin);
		}

		size = VectorLength(self->size) * 3;

		if (self->solid == SOLID_BSP)
			size *= 3;
		else if (self->classID == CID_MOTHER)
			size *= 10;

		if (!self->mass)
			self->mass = size / 10;
	}

	SpawnDebris(self, size, self->s.origin);

	self->s.modelindex = 0;
	self->solid = SOLID_NOT;
	self->deadflag = DEAD_DEAD;

	G_SetToFree(self);
	self->nextthink = level.time + 2;
}

void
BecomeDebris(edict_t *self)
{
	if (self->health<0)
		BecomeDebris2(self, abs(self->health)+10.0f);
	else
		BecomeDebris2(self, 10.0f);
}

void
SprayDebris(edict_t *self, vec3_t spot, byte NoOfChunks, float damage)
{
	byte		magb, mat;
	float		mag, size;
	int			flags = 0;
	int			violence=VIOLENCE_DEFAULT;

	mag = VectorLength(self->mins);

	mat = (byte)(self->gib);
	magb = Clamp(mag, 1.0, 255.0);

	if (mat == GIB_ORGANIC || mat == GIB_INSECT)
	{
		if (blood_level)
			violence = blood_level->value;

		if (violence < VIOLENCE_NORMAL)
		{
			mat = GIB_STONE;
		}
		else if (violence > VIOLENCE_NORMAL)
		{
			NoOfChunks *= (violence - VIOLENCE_NORMAL);
			if (NoOfChunks > 255)
				NoOfChunks = 255;
		}
	}

	if (mat == GIB_ORGANIC || mat == GIB_INSECT)
	{
		if (self->gib == GIB_INSECT)
		{
			flags |= CEF_FLAG8;
			if (!Q_stricmp(self->classname, "monster_tcheckrik_male"))
				flags |= CEF_FLAG7;//use male insect skin on chunks
		}

		if (self->fire_damage_time > level.time || self->svflags&SVF_ONFIRE)
			flags |= CEF_FLAG6;

		gi.CreateEffect(NULL,
						FX_FLESH_DEBRIS,
						flags,
						spot,
						"bdb",
						NoOfChunks, self->mins, magb);
	}
	else
	{
		size = (float)(NoOfChunks/100);
		NoOfChunks = Clamp(size, 1.0, 255.0);

		gi.CreateEffect(NULL,
						FX_DEBRIS,
						flags, spot,
						"bbdb",
						NoOfChunks,
						GIB_STONE,
						self->mins, magb);
	}
}

void
DefaultObjectDieHandler(edict_t *self, G_Message_t *msg)
{
	edict_t	*targ, *inflictor, *attacker;
	float	damage;

	G_ParseMsgParms(msg, MSG_DEATH_FORMAT, &targ, &inflictor, &attacker, &damage);

	G_UseTargets(self, inflictor);

	if (self->target_ent)
		BecomeDebris(self->target_ent);

	BecomeDebris(self);
}

void harpy_take_head(edict_t *self, edict_t *victim, int BodyPart, int frame, int flags);

void ThrowBodyPart(edict_t *self, vec3_t spot, int BodyPart, float damage, int frame)
{//add blood spew to sever loc and blood trail on flying part
	vec3_t	spot2;
	int	flags;

	if (damage)
	{
		if (damage>255)
		{
			damage = 255;
		}
		gi.sound(self, CHAN_VOICE, gi.soundindex("misc/fleshbreak.wav"), 1, ATTN_NORM, 0);
	}

	VectorAdd(self->s.origin, spot, spot2);

	if (self->fire_damage_time > level.time || self->svflags&SVF_ONFIRE)
		flags = CEF_FLAG6;
	else
		flags = 0;

	if (self->gib == GIB_INSECT)
		flags |= CEF_FLAG8;

	if (give_head_to_harpy && take_head_from == self)
	{
		harpy_take_head(give_head_to_harpy, self, BodyPart, frame, flags);
		SprayDebris(self, spot, 5, damage);
		return;
	}

	gi.CreateEffect(NULL,//owner
					FX_BODYPART,//type
					flags,//can't mess with this, sends only 1st byte and effects message
					spot2,//spot,
					"ssbbb",//int int float byte
					(short)frame,//only 1 frame, sorry no anim
					(short)BodyPart,//bitwise - node(s) to leave on
					(byte)damage,//speed
					self->s.modelindex,//my modelindex
					self->s.number);//my number
}

void
ThrowWeapon(edict_t *self, vec3_t spot, int BodyPart, float damage, int frame)
{//same but no blood and metal sound when hits ground
	vec3_t	spot2;

	if (damage > 255)
	{
		damage = 255;
	}

	VectorAdd(self->s.origin, spot, spot2);
	gi.CreateEffect(NULL,//owner
					FX_THROWWEAPON,//type
					0,//can't mess with this, sends only 1st byte and effects message
					spot2,//spot,
					"ssbbb",// int int float byte
					(short)frame,//only 1 frame, sorry no anim
					(short)BodyPart,//bitwise - node(s) to leave on
					(byte)damage,//speed
					self->s.modelindex,//my modelindex
					self->s.number);//my number
}

static void
ItemSpitterSpit(edict_t *self,edict_t *owner,edict_t *attacker)
{
	int i1;
	gitem_t	*item;
	edict_t *newitem;
	vec3_t forward, holdangles,holdorigin;
	float delta;

	if ((!self->target) || (!self->style))
	{
		return;
	}

	self->style = 0;	// Show spitter has been used

	delta =(float) 360 / self->count;
	VectorCopy(owner->s.angles,holdangles);
	holdangles[YAW]= 0;

	for (i1 = 0;i1 < self->count;++i1)
	{
		item = FindItemByClassname(self->target);

		if (!item)	// Must be an object not an item
		{
			newitem = G_Spawn();
			newitem->classname = ED_NewString(self->target, true, TAG_LEVEL);

			AngleVectors(holdangles, forward, NULL, NULL);

			VectorCopy(self->s.origin,newitem->s.origin);
			VectorMA(newitem->s.origin, self->dmg_radius, forward, newitem->s.origin);

			if (self->mass)
				newitem->spawnflags |= self->mass;

			ED_CallSpawn(newitem);

			VectorCopy(newitem->s.origin,holdorigin);
			if (!(self->spawnflags & 1))
				gi.CreateEffect(NULL, FX_PICKUP, 0, holdorigin, "");

		}
		else
		{
			newitem = G_Spawn();
			newitem->movetype = MOVETYPE_STEP;
			AngleVectors(holdangles,forward,NULL,NULL);

			VectorCopy(self->s.origin,newitem->s.origin);
			VectorMA(newitem->s.origin, self->dmg_radius, forward, newitem->s.origin);

			if (self->mass)
				newitem->spawnflags |= self->mass;

			SpawnItem(newitem, item);

			VectorCopy(newitem->s.origin,holdorigin);
			if (!(self->spawnflags & 1))
				gi.CreateEffect(NULL, FX_PICKUP, 0, holdorigin, "");
		}

		holdangles[YAW] += delta;
	}

}

/*QUAKED item_spitter (0 .5 .8) (-4 -4 -4)  (4 4 4)	NOFLASH
When targeted it will spit out an number of items in various directions
-------SPAWN FLAGS -----------
NOFLASH - no flash is created when item is 'spit out'
---------KEYS-----------------
target - classname of item or object being spit out
count - number of items being spit out (default 1)
radius - distance from item_spitter origin that items will be spawned
spawnflags2 - the spawnflags for the item being created.
*/
void
SP_item_spitter(edict_t *self)
{
	self->style = 1;	// To show it hasn't been used yet

	self->movetype = MOVETYPE_NONE;

	VectorSet(self->mins,-4,-4,-4);
	VectorSet(self->maxs,4,4,4);

	self->use = ItemSpitterSpit;

	self->solid = SOLID_NOT;

	if (!self->count)
		self->count = 1;

	self->dmg_radius = st.radius;
	if (st.spawnflags2)
		self->mass = st.spawnflags2;
	else
		self->mass = 0;

	gi.linkentity(self);
}

//=================================================================================

static void Teleporter_Deactivate(edict_t *self, G_Message_t *msg)
{
	self->touch = NULL;
	// if there's an effect out there, kill it
	if (self->enemy)
	{
		G_RemoveEffects(self->enemy, FX_TELEPORT_PAD);
		if (self->enemy->PersistantCFX)
		{
			G_RemovePersistantEffect(self->enemy->PersistantCFX, REMOVE_TELEPORT_PAD);
			self->enemy->PersistantCFX = 0;
		}
		self->enemy = NULL;
	}
}

static void Teleporter_Activate(edict_t *self, G_Message_t *msg)
{
	vec3_t	real_origin;
	edict_t	*effect;

	self->touch = teleporter_touch;

	// if there's no effect already, create a new one
	if (!self->enemy)
	{
		effect = G_Spawn();
		VectorCopy(self->maxs, effect->maxs);
		VectorCopy(self->mins, effect->mins);
		effect->solid = SOLID_NOT;
		effect->s.effects |= EF_NODRAW_ALWAYS_SEND|EF_ALWAYS_ADD_EFFECTS;
		self->enemy = effect;
		gi.linkentity(effect);

		real_origin[0] = ((self->maxs[0] - self->mins[0]) / 2.0) + self->mins[0];
		real_origin[1] = ((self->maxs[1] - self->mins[1]) / 2.0) + self->mins[1];
		real_origin[2] = ((self->maxs[2] - self->mins[2]) / 2.0) + self->mins[2];

		if (!(self->spawnflags & 1))
			effect->PersistantCFX = gi.CreatePersistantEffect(effect, FX_TELEPORT_PAD, CEF_BROADCAST, real_origin, "");
	}
}

void TeleporterStaticsInit()
{
	classStatics[CID_TELEPORTER].msgReceivers[MSG_SUSPEND] = Teleporter_Deactivate;
	classStatics[CID_TELEPORTER].msgReceivers[MSG_UNSUSPEND] = Teleporter_Activate;
}

/*QUAKED misc_teleporter (1 0 0) ? NO_MODEL DEATHMATCH_RANDOM START_OFF MULT_DEST
This creates the teleporter disc that will send us places
Stepping onto this disc will teleport players to the targeted misc_teleporter_dest object.
-------  FIELDS  ------------------
NO_MODEL - makes teleporter invisible
DEATHMATCH_RANDOM - makes the teleporter dump you at random spawn points in deathmatch
START_OFF - Pad has no effect, and won't teleport you anywhere till its activated
MULT_DEST - pad is targeted at more than one destination
---------- KEYS -----------------
style - number of destinations this pad has.

*/
void SP_misc_teleporter (edict_t *ent)
{
	vec3_t	real_origin;
	edict_t	*effect;

	if (!ent->target && (!(ent->spawnflags&DEATHMATCH_RANDOM) || !deathmatch->value))
	{
		gi.dprintf ("teleporter without a target.\n");
		G_FreeEdict(ent);
		return;
	}

	ent->msgHandler = DefaultMsgHandler;
	ent->classID = CID_TELEPORTER;

	ent->movetype = MOVETYPE_NONE;
	ent->svflags |= SVF_NOCLIENT;
	ent->solid = SOLID_TRIGGER;

	gi.setmodel(ent, ent->model);
	gi.linkentity(ent);

	// if we don't have mult dests - probably redundant
	if (!(ent->spawnflags & 8))
		ent->style = 0;

	// if we want an effect on spawn, create it.
	if (!(ent->spawnflags & 4))
	{
		ent->touch = teleporter_touch;

		effect = G_Spawn();
		VectorCopy(ent->maxs, effect->maxs);
		VectorCopy(ent->mins, effect->mins);
		effect->solid = SOLID_NOT;
		effect->s.effects |= EF_NODRAW_ALWAYS_SEND|EF_ALWAYS_ADD_EFFECTS;
		ent->enemy = effect;
		gi.linkentity(effect);

		real_origin[0] = ((ent->maxs[0] - ent->mins[0]) / 2.0) + ent->mins[0];
		real_origin[1] = ((ent->maxs[1] - ent->mins[1]) / 2.0) + ent->mins[1];
		real_origin[2] = ((ent->maxs[2] - ent->mins[2]) / 2.0) + ent->mins[2];

		if (!(ent->spawnflags & 1))
			effect->PersistantCFX = gi.CreatePersistantEffect(effect, FX_TELEPORT_PAD, CEF_BROADCAST, real_origin, "");
	}
}

/*
 * QUAKED misc_teleporter_dest (1 0 0) (-32 -32 -24) (32 32 -16)
 *
 * Point teleporters at these.
 */
void
SP_misc_teleporter_dest(edict_t *ent)
{
	trace_t		tr;
	vec3_t		endpos;

	/* Paril-KEX N64 doesn't display these */
	if (!ent || level.is_n64)
	{
		return;
	}

	ent->s.skinnum = 0;
	ent->solid = SOLID_NOT;
	VectorSet(ent->mins, -32, -32, -24);
	VectorSet(ent->maxs, 32, 32, -16);
	gi.linkentity(ent);

	VectorCopy(ent->s.origin, endpos);
	endpos[2] -= 500;
	tr = gi.trace(ent->s.origin, vec3_origin, vec3_origin, endpos, NULL, CONTENTS_WORLD_ONLY|MASK_PLAYERSOLID);

	VectorCopy(tr.endpos,ent->last_org);
	ent->last_org[2] -= mins[2];
}

extern void use_target_changelevel (edict_t *self, edict_t *other, edict_t *activator);
static void
misc_magic_portal_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf)
{
	edict_t *ent=NULL;

	if (level.time < self->touch_debounce_time)
		return;

	if (!other->client)		// Not a player
		return;

	ent = G_Find (ent, FOFS(targetname), self->target);
	if (!ent)
	{	// No target.  Don't do anything.
//		Com_Printf("Portal has no target.\n");
	}
	else
	{
		use_target_changelevel(ent, self, other);
	}

	self->touch_debounce_time = level.time + 4.0;

	return;
}

static void
misc_magic_portal_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (level.time < self->impact_debounce_time)
		return;

	if (self->solid == SOLID_NOT)
	{
		int style = self->style;
		int count = self->count;
		// We aren't engaged yet.  Make solid and start the effect.
		self->solid = SOLID_TRIGGER;
		self->touch = misc_magic_portal_touch;
		self->PersistantCFX = gi.CreatePersistantEffect(self, FX_MAGIC_PORTAL, CEF_BROADCAST, self->s.origin,
								"vbb", self->s.angles, (byte)style, (byte)count);
		self->s.effects &= ~EF_DISABLE_EXTRA_FX;
	}
	else
	{	// We were on, now turn it off.
		self->solid = SOLID_NOT;
		self->touch = NULL;
		// remove the persistant effect
		if (self->PersistantCFX)
		{
			G_RemovePersistantEffect(self->PersistantCFX, REMOVE_PORTAL);
			self->PersistantCFX = 0;
		}

		self->s.effects |= EF_DISABLE_EXTRA_FX;
	}

	gi.linkentity(self);

	self->impact_debounce_time = level.time + 4.0;
}

/*QUAKED misc_magic_portal (1 .5 0) (-16 -16 -32) (16 16 32)  START_OFF
A magical glowing portal. Triggerable.
-------  FIELDS  ------------------
START_OFF - portal will start off
-----------------------------------
angles - manipulates the facing of the effect as normal.
style - 0-blue, 1-red, 2-green
count - Close after 1-255 seconds.  0 means stay until triggered.

In order to be functional as a world teleport,
  it must target a target_changelevel

*/
void
SP_misc_magic_portal(edict_t *self)
{
	// Set up the basics.
	VectorSet(self->mins, -16, -16, -32);
	VectorSet(self->maxs, 16, 16, 32);
	VectorSet(self->rrs.scale, 1, 1, 1);
	self->mass = 250;
	self->friction = 0;
	self->gravity = 0;
	self->s.effects |= EF_ALWAYS_ADD_EFFECTS;
	self->svflags |= SVF_ALWAYS_SEND;
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	self->use = misc_magic_portal_use;

	if (!(self->spawnflags & START_OFF))
	{	// Set up the touch function, since this baby is live.
		misc_magic_portal_use(self, NULL, NULL);
	}

	gi.linkentity(self);
}

static void flame_touch (edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf)
{
	if (other->damage_debounce_time < level.time)
	{
		other->damage_debounce_time = level.time + 0.2;

		T_Damage (other, world, world, other->s.origin, vec3_origin, vec3_origin, 10, 0, DAMAGE_SPELL|DAMAGE_AVOID_ARMOR,MOD_DIED);//Fixme: propper params.
	}
}

static void
flame_think(edict_t *self)
{
	self->nextthink = level.time + 200;
}

/* Server-side thinker for non-looping ambient sounds.
   Ports the logic from client-side fx_sound.c so the server directly
   plays random ambient sound samples on a periodic basis. */
static void
soundambient_server_think(edict_t *self)
{
	int chance;
	char soundname[MAX_QPATH] = {0};
	int style = Q_ftol(self->style);
	int att = Q_ftol(self->attenuation);
	float vol = self->volume;

	/* Choose a sound based on style (matches client fx_sound.c) */
	switch(style)
	{
	case AS_SEAGULLS:
		chance = randk() % 3;
		snprintf(soundname, sizeof(soundname), "ambient/gull%d.wav", chance + 1);
		break;
	case AS_BIRDS:
		chance = randk() % 10;
		snprintf(soundname, sizeof(soundname), "ambient/bird%d.wav", chance + 1);
		break;
	case AS_CRICKETS:
		chance = randk() % 3;
		snprintf(soundname, sizeof(soundname), "ambient/cricket%d.wav", chance + 1);
		break;
	case AS_FROGS:
		chance = randk() % 2;
		if (chance)
		{
			strcpy(soundname, "ambient/frog.wav");
		}
		else
		{
			strcpy(soundname, "ambient/frog2.wav");
		}
		break;
	case AS_CRYING:
		chance = randk() % 4;
		switch(chance)
		{
			case 0: strcpy(soundname, "ambient/femcry1.wav"); break;
			case 1: strcpy(soundname, "ambient/femcry2.wav"); break;
			case 2: strcpy(soundname, "ambient/kidcry1.wav"); break;
			default: strcpy(soundname, "ambient/kidcry2.wav"); break;
		}
		break;
	case AS_MOSQUITOES:
		chance = randk() % 2;
		snprintf(soundname, sizeof(soundname), "ambient/insects%d.wav", chance + 1);
		break;
	case AS_BUBBLES:
		strcpy(soundname, "ambient/bubbles.wav");
		break;
	case AS_BELL:
		strcpy(soundname, "ambient/bell.wav");
		break;
	case AS_FOOTSTEPS:
		chance = randk() % 3;
		switch(chance)
		{
			case 0: strcpy(soundname, "ambient/runaway1.wav"); break;
			case 1: strcpy(soundname, "ambient/runaway2.wav"); break;
			default: strcpy(soundname, "ambient/sewerrun.wav"); break;
		};
		break;
	case AS_MOANS:
		chance = randk() % 5;
		switch(chance)
		{
			case 0: strcpy(soundname, "ambient/moan1.wav"); break;
			case 1: strcpy(soundname, "ambient/moan2.wav"); break;
			case 2: strcpy(soundname, "ambient/scream1.wav"); break;
			case 3: strcpy(soundname, "ambient/scream2.wav"); break;
			default: strcpy(soundname, "ambient/coughing.wav"); break;
		};
		break;
	case AS_SEWERDRIPS:
		chance = randk() % 3;
		snprintf(soundname, sizeof(soundname), "ambient/sewerdrop%d.wav", chance + 1);
		break;
	case AS_WATERDRIPS:
		chance = randk() % 3;
		snprintf(soundname, sizeof(soundname), "ambient/waterdrop%d.wav", chance + 1);
		break;
	case AS_HEAVYDRIPS:
		chance = randk() % 3;
		snprintf(soundname, sizeof(soundname), "ambient/soliddrop%d.wav", chance + 1);
		break;
	case AS_WINDCHIME:
		strcpy(soundname, "ambient/windchimes.wav");
		break;
	case AS_BIRD1:
		strcpy(soundname, "ambient/bird5.wav");
		break;
	case AS_BIRD2:
		strcpy(soundname, "ambient/bird8.wav");
		break;
	case AS_GONG:
		strcpy(soundname, "ambient/gong.wav");
		break;
	case AS_ROCKS:
		chance = randk() % 3;
		switch(chance)
		{
			case 0: strcpy(soundname, "ambient/rocks1.wav"); break;
			case 1: strcpy(soundname, "ambient/rocks4.wav"); break;
			default: strcpy(soundname, "ambient/rocks5.wav"); break;
		};
		break;
	case AS_CAVECREAK:
		strcpy(soundname, "ambient/cavecreak1.wav");
		break;
	default:
		gi.dprintf("ERROR:  invalid ambient sound type :%d at x:%f  y:%f  z:%f\n", style,
			self->s.origin[0], self->s.origin[1], self->s.origin[2]);
		break;
	}

	if (soundname[0])
	{
		/* play the sound from this entity on the server so clients hear it */
		gi.sound(self, CHAN_AUTO, gi.soundindex(soundname), vol, att, 0);
		/* schedule next play */
		self->nextthink = level.time + (Q_ftol(self->wait) * flrand(.5, 1.5));
	}
}


static void
soundambient_think(edict_t *self)
{
	byte attenuation, volume;

	attenuation = Q_ftol(self->attenuation);
	volume = Q_ftol(self->volume * 255);

	self->s.sound_data = (volume & ENT_VOL_MASK) | attenuation;

	// if its a looping sound, create it on this entity
	switch ((int)(self->style))
	{
	case AS_FIRE:
		self->s.sound = gi.soundindex("ambient/fireplace.wav");
		break;
	case AS_WATERLAPPING:
		self->s.sound = gi.soundindex("ambient/waterlap.wav");
		break;
	case AS_OCEAN:
		self->s.sound = gi.soundindex("ambient/ocean.wav");
		break;
	case AS_SMALLFOUNTAIN:
		self->s.sound = gi.soundindex("ambient/smallfountain.wav");
		break;
	case AS_LARGEFOUNTAIN:
		self->s.sound = gi.soundindex("ambient/fountainloop.wav");
		break;
	case AS_SEWERWATER:
		self->s.sound = gi.soundindex("ambient/sewerflow.wav");
		break;
	case AS_OUTSIDEWATERWAY:
		self->s.sound = gi.soundindex("ambient/river.wav");
		break;
	case AS_CAULDRONBUBBLE:
		self->s.sound = gi.soundindex("ambient/cauldronbubble.wav");
		break;
	case AS_HUGEWATERFALL:
		self->s.sound = gi.soundindex("ambient/hugewaterfall.wav");
		break;
	case AS_MUDPOOL:
		self->s.sound = gi.soundindex("ambient/mudpool.wav");
		break;
	case AS_WINDEERIE:
		self->s.sound = gi.soundindex("ambient/windeerie.wav");
		break;
	case AS_WINDNOISY:
		self->s.sound = gi.soundindex("ambient/windnoisy.wav");
		break;
	case AS_WINDSOFTHI:
		self->s.sound = gi.soundindex("ambient/windsofthi.wav");
		break;
	case AS_WINDSOFTLO:
		self->s.sound = gi.soundindex("ambient/windsoftlow.wav");
		break;
	case AS_WINDSTRONG1:
		self->s.sound = gi.soundindex("ambient/windstrong1.wav");
		break;
	case AS_WINDSTRONG2:
		self->s.sound = gi.soundindex("ambient/windstrong2.wav");
		break;
	case AS_WINDWHISTLE:
		self->s.sound = gi.soundindex("ambient/windwhistle.wav");
		break;
	case AS_CONVEYOR:
		self->s.sound = gi.soundindex("objects/conveyor.wav");
		break;
	case AS_BUCKETCONVEYOR:
		self->s.sound = gi.soundindex("objects/bucketconveyor.wav");
		break;
	case AS_SPIT:
		self->s.sound = gi.soundindex("objects/spit.wav");
		break;
	default:
		/* Server-side ambient sound: schedule a think function that will
		   pick and play periodic one-shot ambient sounds on the server
		   instead of creating a client-side persistent FX_SOUND effect. */
		/* set up server-side periodic sound thinker and schedule first play */
		self->think = soundambient_server_think;
		/* schedule first play after roughly wait +/-50% */
		self->nextthink = level.time + (Q_ftol(self->wait) * flrand(.5, 1.5));
		break;
	}

	self->count = 1;	// This is just a flag to show it's on

	/* If this entity is using a looping s.sound, we don't need a thinker; clear it.
	   Otherwise leave the previously assigned thinker (server-shot ambient). */
	if (self->s.sound)
	{
		self->think = NULL;
	}
}

static void
sound_ambient_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (self->count)	// This is just a flag to show it's on
	{
		self->nextthink = 0;
		self->count = 0;
	}
	else
	{
		soundambient_think(self);
	}
}

static void
sound_ambient_init(edict_t *self)
{
	VectorSet(self->mins,-4,-4,-4);
	VectorSet(self->maxs,4,4,4);

	self->movetype = MOVETYPE_NONE;

	if (self->attenuation <= 0.01)
	{
		self->attenuation = 1;
	}

	if (self->volume <= 0.01)
	{
		self->volume = .5;
	}

	if (self->wait < 1)
	{
		self->wait = 10;
	}

	self->s.effects |= EF_NODRAW_ALWAYS_SEND;

	if (!(self->spawnflags & 2))
	{
		self->nextthink = level.time + 2.5;
		self->think = soundambient_think;
	}

	// if we are asked to do a sound of type zero, free this edict, since its obviously bogus
	if (!self->style)
	{
		gi.dprintf("Bogus ambient sound at x:%f y:%f z:%f\n",self->s.origin[0], self->s.origin[1],self->s.origin[2]);
		G_SetToFree(self);
		return;
	}

	// if we are non local, clear the origin of this object
	if (self->spawnflags & 1)
	{
		VectorClear(self->s.origin);
	}
	else
	{
		// if we are here, then this ambient sound should have an origin
		assert(Vec3NotZero(self->s.origin));
	}

	self->use = sound_ambient_use;

	gi.linkentity(self);
}

/*
 * QUAKED sound_ambient_cloudfortress (1 0 0) (-4 -4 0) (4 4 4) NON_LOCAL START_OFF
 *
 * Generates an ambient sound for cloud fortress levels
 * -------  FLAGS  ------------------
 * NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
 * wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
 * START_OFF - starts off, can be triggered on
 * -------  KEYS  ------------------
 * style:
 *   1 - Cauldron bubbling (looping sound)
 *   2 - wind, low, eerie (looping)
 *   3 - wind, low, noisy (looping)
 *   4 - wind, high, soft (looping)
 *   5 - wind, low, soft (looping)
 *   6 - wind, low, strong (looping)
 *   7 - wind, high, strong (looping)
 *   8 - wind, whistling, strong (looping)
 *
 * attenuation (how quickly sound drops off from origin)
 *   0 - heard over entire level (default)
 *   1 -
 *   2 -
 *   3 - diminish very rapidly with distance
 *
 * volume   range of .1 to 1   (default .5)
 *   0 - silent
 *   1 - full volume
 * -----------------------------------
 */
void
SP_sound_ambient_cloudfortress(edict_t *self)
{
	sound_ambient_init(self);

	self->style = CloudSoundID[self->style];
}

/*QUAKED sound_ambient_mine (1 0 0) (-4 -4 0) (4 4 4) NON_LOCAL START_OFF
Generates an ambient sound for mine levels
-------  FLAGS  ------------------
NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
START_OFF - starts off, can be triggered on
-------  KEYS  ------------------
style
1 - Mud pool bubbling (looping)
2 - Rocks falling (3 sounds)
3 - wind, low, eerie (looping)
4 - wind, low, soft (looping)
5 - conveyor belt (looping)
6 - bucket conveyor belt (looping)
7 - three different creaks of heavy timbers

attenuation  (how quickly sound drops off from origin)
   0 - heard over entire level (default)
   1 -
   2 -
   3 - diminish very rapidly with distance

volume   range of .1 to 1   (default .5)
  0 - silent
  1 - full volume
-----------------------------------
*/
void SP_sound_ambient_mine (edict_t *self)
{
	sound_ambient_init(self);

	self->style = MineSoundID[self->style];
}

/*QUAKED sound_ambient_hive (1 0 0) (-4 -4 0) (4 4 4) NON_LOCAL  START_OFF
Generates an ambient sound for hive levels
-------  FLAGS  ------------------
NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
START_OFF - starts off, can be triggered on
-------  KEYS  ------------------
style
1 - gong
2 - wind, low, eerie (looping)
3 - wind, low, noisy (looping)
4 - wind, high, soft (looping)
5 - wind, low, soft (looping)
6 - wind, low, strong (looping)
7 - wind, high, strong (looping)
8 - wind, whistling, strong (looping)

attenuation  (how quickly sound drops off from origin)
   0 - heard over entire level (default)
   1 -
   2 -
   3 - diminish very rapidly with distance

volume   range of .1 to 1   (default .5)
  0 - silent
  1 - full volume
-----------------------------------
*/
void SP_sound_ambient_hive (edict_t *self)
{
	sound_ambient_init(self);

	self->style = HiveSoundID[self->style];
}

/*QUAKED sound_ambient_andoria (1 0 0) (-4 -4 0) (4 4 4) NON_LOCAL  START_OFF
Generates an ambient sound for andoria levels
-------  FLAGS  ------------------
NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
START_OFF - starts off, can be triggered on
-------  KEYS  ------------------
style
1 - small fountain (constant loop)
2 - large fountain (constant loop)
3 - water running out of sewer (constant loop)
4 - rushing waterway outside (constant loop)
5 - wind chime

attenuation  (how quickly sound drops off from origin)
   0 - heard over entire level (default)
   1 -
   2 -
   3 - diminish very rapidly with distance

volume   range of .1 to 1   (default .5)
  0 - silent
  1 - full volume
-----------------------------------
*/
void SP_sound_ambient_andoria (edict_t *self)
{
	sound_ambient_init(self);

	self->style = AndoriaSoundID[self->style];
}

/*QUAKED sound_ambient_swampcanyon (1 0 0) (-4 -4 0) (4 4 4) NON_LOCAL  START_OFF
Generates an ambient sound for swamp or canyon levels
-------  FLAGS  ------------------
NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
START_OFF - starts off, can be triggered on
-------  KEYS  ------------------
style
1 - bird, quick, high pitch
2 - bird, low, medium pitch
3 - huge waterfall
4 - mud pool bubbling (looping)
5 - wind, low, eerie (looping)
6 - wind, low, noisy (looping)
7 - wind, high, soft (looping)
8 - wind, low, soft (looping)
9 - wind, low, strong (looping)
10 - wind, high, strong (looping)
11 - wind, whistling, strong (looping)

attenuation  (how quickly sound drops off from origin)
   0 - heard over entire level (default)
   1 -
   2 -
   3 - diminish very rapidly with distance

volume   range of .1 to 1   (default .5)
  0 - silent
  1 - full volume
-----------------------------------
*/

static int SwampCanyonSoundID[AS_MAX] =
{
	AS_NOTHING,
	AS_BIRD1,
	AS_BIRD2,
	AS_HUGEWATERFALL,
	AS_MUDPOOL,
	AS_WINDEERIE,
	AS_WINDNOISY,
	AS_WINDSOFTHI,
	AS_WINDSOFTLO,
	AS_WINDSTRONG1,
	AS_WINDSTRONG2,
	AS_WINDWHISTLE,
};

void SP_sound_ambient_swampcanyon (edict_t *self)
{
	self->style = SwampCanyonSoundID[self->style];
	sound_ambient_init(self);
}

/*QUAKED sound_ambient_silverspring (1 0 0) (-4 -4 -4) (4 4 4) NON_LOCAL  START_OFF
Generates an ambient sound for silverspring levels
-------  FLAGS  ------------------
NON_LOCAL - sound occurs everywhere in the level - attenuation is not operative with this type of sound
wait    amount of seconds to wait + or - 50% before spawning sound again (default is 10 seconds)
START_OFF - starts off, can be triggered on
-------  KEYS  ------------------
style :
1 - fire (looping)
2 - water lapping (looping)
3 - seagulls (2 random calls)
4 - ocean
5 - birds (10 random bird calls)
6 - crickets (3 random chirps)
7 - frogs (2 random ribbets)
8 - distant women/children crying (4 total)
9 - mosquitoes (2 random sounds)
10 - bubbles
11 - bell tolling
12 - footsteps (3 random sounds)
13 - moans/screams/coughing (5 random sounds)
14 - Sewer drips (3 random sounds)
15 - Water drips (3 random sounds)
16 - Solid drips - heavy liquid (3 random sounds)
17 - Cauldron bubbling (looping sound)
18 - Creaking for the spit that's holding the elf over a fire

attenuation  (how quickly sound drops off from origin)
0 - heard over entire level (default)
1 -
2 -
3 - diminish very rapidly with distance

volume   range of .1 to 1   (default .5)
  0 - silent
  1 - full volume
-----------------------------------
*/
void
SP_sound_ambient_silverspring(edict_t *self)
{
	self->style = SilverSpringSoundID[self->style];
	sound_ambient_init(self);
}

/*QUAKED misc_remote_camera (0 0.5 0.8) (-4 -4 -4) (4 4 4) ACTIVATING SCRIPTED NO_DELETE

	pathtarget	- holds the name of the camera's owner entity (if any).
	target		- holds the name of the entity to be looked at.
	spawnflags	- 1 only the activating client will see the remote camera view.
	            - 2 this is a scripted camera
				- 4 don't delete camera
*/

static void
remove_camera(edict_t *self)
{
	if (self->spawnflags & 1)
	{
		/* Just for the activator. */
		self->activator->client->RemoteCameraLockCount--;
	}
	else
	{
		/* for all clients */
		int i;

		for(i = 0; i < game.maxclients; i++)
		{
			edict_t *cl_ent;

			cl_ent = g_edicts + 1 + i;

			if (!cl_ent->inuse)
			{
				continue;
			}

			cl_ent->client->RemoteCameraLockCount--;
		}
	}

	if (!(self->spawnflags & 4))
	{
		G_FreeEdict(self);
	}
}

static void
misc_remote_camera_think(edict_t *self)
{
	// ********************************************************************************************
	// Attempt to find my owner entity (i.e. what I'm fixed to). If nothing is found, then my
	// position will remain unchanged.
	// ********************************************************************************************

	if (self->pathtarget)
	{
		self->enemy = G_Find(NULL, FOFS(targetname), self->pathtarget);
	}

	if (self->enemy || (self->spawnflags & 2))
	{
		/* I am attatched to another (possibly moving) entity, so update my position. */
		if (self->enemy)
		{
			VectorCopy(self->enemy->s.origin, self->s.origin);
		}
	}

	// ********************************************************************************************
	// Find my target entity and then orientate myself to look at it.
	// ********************************************************************************************

	if ((self->teamchain = G_Find(NULL, FOFS(targetname), self->target)))
	{
		/* Calculate the angles from myself to my target. */
		vec3_t	forward;

		VectorSubtract(self->teamchain->s.origin, self->s.origin, forward);
		VectorNormalize(forward);
		VectoAngles(forward, self->s.angles);
		self->s.angles[PITCH] = -self->s.angles[PITCH];

	}

	// Think again or remove myself?

	if (self->spawnflags & 2)
	{
		self->nextthink = level.time+FRAMETIME;
	}
	else
	{
		self->delay -= 0.1;

		if (self->delay >= 0.0)
		{
			self->nextthink = level.time + 0.1;
		}
		else
		{
			remove_camera(self);
		}
	}
}

static void
Use_misc_remote_camera(edict_t *self, edict_t *other, edict_t *activator)
{
	vec3_t forward;

	// ********************************************************************************************
	// If I am already active, just return, else flag that I am active.
	// ********************************************************************************************

	if (self->count)
	{
		if (self->spawnflags & 2)
		{
			/* I am a scripted camera, so free myself before returning. */
			remove_camera(self);
		}

		return;
	}

	self->count = 1;

	// ********************************************************************************************
	// Signal to client(s) that a remote camera view is active,
	// ********************************************************************************************

	if (self->spawnflags & 1)
	{
		// Signal to just the activator (i.e. person who was ultimately responsible for triggering the
		// remote camera) that their camera view has changed to a remote camera view..

		self->activator = activator;
		self->activator->client->RemoteCameraLockCount++;
		self->activator->client->RemoteCameraNumber = self->s.number;
	}
	else
	{
		/* Signal to all clients that their camera view has changed to a remote camera view.. */
		int i;

		for (i = 0; i < game.maxclients; i++)
		{
			edict_t *cl_ent;

			cl_ent = g_edicts + 1 + i;

			if (!cl_ent->inuse)
			{
				continue;
			}

			cl_ent->client->RemoteCameraLockCount ++;

			cl_ent->client->RemoteCameraNumber = self->s.number;
		}
	}

	// ********************************************************************************************
	// Attempt to find my owner entity (i.e. what I'm fixed to). If nothing is found, then I am a
	// static camera so set up my position here (it will remain unchanged hereafter).
	// ********************************************************************************************

	if (!self->pathtarget)
	{
		// I am static, so set up my position (which will not change hereafter).

		if (self->spawnflags & 1)
		{
			/* Just for the activator. */
			self->enemy = NULL;
		}
		else
		{
			/* For all clients. */
			int i;

			self->enemy = NULL;

			for (i = 0; i < game.maxclients; i++)
			{
				edict_t *cl_ent;

				cl_ent = g_edicts + 1 + i;

				if (!cl_ent->inuse)
				{
					continue;
				}
			}
		}
	}
	else
	{
		self->enemy = G_Find(NULL, FOFS(targetname), self->pathtarget);

		if (self->enemy || (self->spawnflags & 2))
		{
			/* I am attatched to another (possibly moving) entity, so update my position. */
			if (self->enemy)
			{
				VectorCopy(self->enemy->s.origin, self->s.origin);
			}
		}
	}
	// ********************************************************************************************
	// Find my target entity and then orientate myself to look at it.
	// ********************************************************************************************

	self->teamchain = G_Find(NULL, FOFS(targetname), self->target);
	VectorSubtract(self->teamchain->s.origin, self->s.origin, forward);
	VectorNormalize(forward);
	VectoAngles(forward, self->s.angles);
	self->s.angles[PITCH] = -self->s.angles[PITCH];

	// ********************************************************************************************
	// Setup next think stuff.
	// ********************************************************************************************

	self->think = misc_remote_camera_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_remote_camera(edict_t *self)
{
	self->enemy = self->teamchain = NULL;

	if (!self->target)
	{
		gi.dprintf("Object 'misc_remote_camera' without a target.\n");
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	VectorSet(self->mins,-4, -4, -4);
	VectorSet(self->maxs, 4, 4, 4);
	self->count = 0;

	self->use = Use_misc_remote_camera;
	gi.linkentity(self);
}

//A check to see if ent should reflect
qboolean
EntReflecting(edict_t *ent, qboolean checkmonster, qboolean checkplayer)
{
	if (!ent)
	{
		return false;
	}

	if (checkmonster)
	{
		if (ent->svflags & SVF_MONSTER && ent->svflags & SVF_REFLECT)
		{
			return true;
		}
	}

	if (checkplayer)
	{
		if (ent->client)
		{
			if (ent->client->playerinfo.reflect_timer > level.time)
			{
				return true;
			}
			// possibly, we might want to reflect this if the player has gold armor
			else if ((ent->client->pers.armortype == ARMOR_TYPE_GOLD) &&
				(ent->client->pers.armor_count) && (irand(0,100) < 30))
			{
				return true;
			}
		}
	}

	return false;
}

void
SkyFly(edict_t *self)
{
	G_SetToFree(self);
	return;
}

static void
fire_spark_think(edict_t *self)
{
	if (self->delay && self->delay < level.time)
	{
		G_FreeEdict(self);
		return;
	}

	self->think = fire_spark_think;
	self->nextthink = level.time + 0.1;//self->wait;
}

static void fire_spark_gone (edict_t *self, edict_t *other, edict_t *activator)
{
	self->use = NULL;
	G_RemoveEffects(self, FX_SPARKS);
	G_FreeEdict(self);
}

static void
fire_spark_use(edict_t *self, edict_t *other, edict_t *activator)
{
	gi.CreateEffect(self, FX_SPARKS, CEF_FLAG6 | CEF_FLAG7 | CEF_FLAG8, self->s.origin, "d", vec3_up);

	self->use = fire_spark_gone;

	self->think = fire_spark_think;
	self->nextthink = level.time + 0.1;
}

/*QUAKED misc_fire_sparker (0 0 0) (-4 -4 0) (4 4 8) FIREBALL

  FIREBALL - more of a poofy fireball trail

  Fires of sparks when used...
  used a second time removes it

  "delay" - how long to live for... (default is forever)
*/

void
SP_misc_fire_sparker(edict_t *self)
{

	if (self->spawnflags & 1)
		self->s.effects |= EF_MARCUS_FLAG1;

	self->svflags |= SVF_ALWAYS_SEND;
	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NOCLIP;
	self->clipmask = 0;

	self->use = fire_spark_use;
}

/*
 * QUAKED misc_amb4 (1 0 0) (-16 -16 -16) (16 16 16)
 * Mal's amb4 loop entity
 */
static int amb4sound;

void
amb4_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->nextthink = level.time + 2.0;
	gi.sound(ent, CHAN_VOICE, amb4sound, 1, ATTN_NONE, 0);
}

void
SP_misc_amb4(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->think = amb4_think;
	ent->nextthink = level.time + 1;
	amb4sound = gi.soundindex("world/amb4.wav");
	gi.linkentity(ent);
}

/*
 * QUAKED misc_nuke (1 0 0) (-16 -16 -16) (16 16 16)
 */
void
use_nuke(edict_t *self, edict_t *other, edict_t *activator)
{
	edict_t *from = g_edicts;

	if (!self)
	{
		return;
	}

	for ( ; from < &g_edicts[globals.num_edicts]; from++)
	{
		if (from == self)
		{
			continue;
		}

		if (from->client)
		{
			T_Damage(from, self, self, vec3_origin, from->s.origin,
					vec3_origin, 100000, 1, 0, MOD_TRAP);
		}
		else if (from->svflags & SVF_MONSTER)
		{
			G_FreeEdict(from);
		}
	}

	self->use = NULL;
}

void
SP_misc_nuke(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->use = use_nuke;
}

void
misc_nuke_core_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->svflags & SVF_NOCLIENT)
	{
		self->svflags &= ~SVF_NOCLIENT;
	}
	else
	{
		self->svflags |= SVF_NOCLIENT;
	}
}

/*
 * QUAKED misc_nuke_core (1 0 0) (-16 -16 -16) (16 16 16)
 *
 * toggles visible/not visible. starts visible.
 */
void
SP_misc_nuke_core(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/core/tris.md2");
	gi.linkentity(ent);

	ent->use = misc_nuke_core_use;
}

/*
 * QUAKED misc_flare (1.0 1.0 0.0) (-32 -32 -32) (32 32 32) RED GREEN BLUE LOCK_ANGLE
 * Creates a flare seen in the N64 version.
 */
#define SPAWNFLAG_FLARE_RED 1
#define SPAWNFLAG_FLARE_GREEN 2
#define SPAWNFLAG_FLARE_BLUE 4
#define SPAWNFLAG_FLARE_LOCK_ANGLE 8

void
misc_flare_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->svflags ^= SVF_NOCLIENT;
	gi.linkentity(self);
}

void
SP_misc_flare(edict_t* ent)
{
	int i;

	ent->s.modelindex = gi.modelindex("misc/flare.tga");
	ent->s.frame = 0;
	ent->s.renderfx = RF_FLARE;
	ent->solid = SOLID_NOT;

	/* Radius saved to scale */
	for (i = 0; i < 3; i++)
	{
		ent->rrs.scale[i] = st.radius;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_RED)
	{
		ent->s.renderfx |= RF_SHELL_RED;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_GREEN)
	{
		ent->s.renderfx |= RF_SHELL_GREEN;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_BLUE)
	{
		ent->s.renderfx |= RF_SHELL_BLUE;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_LOCK_ANGLE)
	{
		ent->s.renderfx |= RF_FLARE_LOCK_ANGLE;
	}

	if (st.image && *st.image)
	{
		ent->s.renderfx |= RF_CUSTOMSKIN;
		ent->s.modelindex = gi.modelindex(st.image);
	}

	VectorSet(ent->mins, -32, -32, -32);
	VectorSet(ent->maxs, 32, 32, 32);

	ent->s.modelindex2 = Q_max(st.fade_start_dist, 0);
	ent->s.modelindex3 = Q_max(st.fade_end_dist, 0);
	ent->s.skinnum = st.rgba;
	if (!ent->s.skinnum)
	{
		ent->s.skinnum = -1;
	}

	if (ent->targetname)
	{
		ent->use = misc_flare_use;
	}

	gi.linkentity(ent);
}

void
misc_hologram_think(edict_t *ent)
{
	ent->s.angles[1] += 100 * FRAMETIME;
	ent->nextthink = level.time + FRAMETIME;
	ent->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */
}

void misc_hologram_infinity_think(edict_t *self);

void
misc_hologram_infinity_destroy(edict_t *self)
{
	self->s.modelindex = 0;
	self->spawnflags |= 1;
	self->think = misc_hologram_infinity_think;
}

void
misc_hologram_infinity_gib(edict_t *self)
{
	int i;

	/* Gib explosion, throw 8 hologram gibs */
	for (i = 0; i < 8; i++)
	{
		const char *model;
		float rnd;

		rnd = frandk();

		if (rnd < 0.25f)
		{
			model = "models/objects/gibs/blood/tris.md2";
		}
		else if (rnd < 0.5f)
		{
			model = "models/objects/gibs/meat1/tris.md2";
		}
		else if (rnd < 0.75f)
		{
			model = "models/objects/gibs/meat2/tris.md2";
		}
		else
		{
			model = "models/objects/gibs/meat3/tris.md2";
		}

		ThrowGib(self, model, 8, GIB_ORGANIC);
	}

	M_SetAnimGroupFrame(self, "headless", false);
	self->think = misc_hologram_infinity_destroy;
	self->nextthink = level.time + 2.0f;
}

void
misc_hologram_infinity_think(edict_t *self)
{
	/* Animate flicker */
	if (self->s.modelindex != 0)
	{
		int ofs_frames = 0, num_frames = 1;

		M_SetAnimGroupFrameValues(self, "headless", &ofs_frames, &num_frames, 0);

		self->s.frame++;
		if (self->s.frame >= ofs_frames)
		{
			self->s.frame = 0;
		}
	}

	/* hologram flicker */
	self->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */
	self->nextthink = level.time + FRAMETIME;
}

/*
 * Player interaction with hologram.
 */
void
misc_hologram_infinity_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	self->s.modelindex = gi.modelindex("models/objects/holo/tris.md2");

	if (self->spawnflags & 1)
	{
		self->spawnflags &= ~1;
		self->think = misc_hologram_infinity_think;
	}
	else
	{
		/* trigger gib explosion next think */
		self->think = misc_hologram_infinity_gib;
	}
}

/*
 * QUAKED misc_hologram (1.0 1.0 0.0) (-16 -16 0) (16 16 32)
 *
 * Ship hologram seen in the N64 version or infinity hologram.
 */
void
SP_misc_hologram(edict_t *ent)
{
	const dmdxframegroup_t * frames;
	int num, modelindex;

	ent->solid = SOLID_NOT;
	ent->rrs.effects = EF_HOLOGRAM;

	/* Check infinity hologram model */
	modelindex = gi.modelindex("models/objects/holo/tris.md2");
	frames = gi.GetModelInfo(modelindex, &num, NULL, NULL);

	if (frames && (num > 0))
	{
		ent->s.modelindex = 0;
		ent->use = misc_hologram_infinity_use;
		ent->think = misc_hologram_infinity_think;
	}
	else
	{
		ent->think = misc_hologram_think;
		VectorSet(ent->rrs.scale, 0.75f, 0.75f, 0.75f);
	}

	ent->nextthink = level.time + FRAMETIME;
	ent->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */

	gi.linkentity(ent);
}

void
misc_lightning_think(edict_t *self)
{
	/* Randomly decide whether to play thunder sound or just reschedule */
	if (frandk() < 0.38f)
	{
		/* Schedule another quick think without sound */
		self->nextthink = level.time + frandk();
	}
	else
	{
		float attenuation = 0.0f;
		float volume = 1.0f;
		char *soundname;
		int soundindex;

		/* Play thunder sound effect */
		if (frandk() >= 0.5f)
		{
			soundname = "world/amb2.wav";
		}
		else
		{
			soundname = "world/amb1.wav";
		}

		soundindex = gi.soundindex(soundname);
		gi.positioned_sound(self->s.origin, self, CHAN_AUTO, soundindex, 1.0, ATTN_NORM, 0);
		gi.sound(self, CHAN_AUTO, soundindex, volume, attenuation, 0);

		/* Schedule next thunder event */
		self->nextthink = level.time + 38.0f + frandk() * 28.0f;
	}
}

/*
 * QUAKED misc_lightning (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: Lightning sound spawner.
 */
void
SP_misc_lightning(edict_t *self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex = 0;
	self->classname = "misc_lightning";

	self->think = misc_lightning_think;
	self->nextthink = level.time + 8.0f + frandk() * 8.0f;

	gi.linkentity(self);
}

void
misc_text_caption_use(edict_t *self, edict_t *other, edict_t *activator)
{
	char filepath[MAX_QPATH];
	void *raw = NULL;
	int len;

	if (!self || !self->message || !activator || !activator->client)
	{
		return;
	}

	if (!strncmp(self->message, "infinity/", 9) ||
		!strncmp(self->message, "infinity\\", 9))
	{
		/* infinity demo has infinity prefix */
		Q_strlcpy(filepath, self->message + 9, sizeof(filepath));
	}
	else
	{
		Q_strlcpy(filepath, self->message, sizeof(filepath));
	}

	Q_replacebackslash(filepath);

	len = gi.LoadFile(filepath, &raw);
	if (len > 0 && raw)
	{
		char *buf;

		buf = malloc(len + 1);
		if (buf)
		{
			memcpy(buf, raw, len);
			buf[len] = 0;
			gi.centerprintf(activator, "%s", buf);
			free(buf);
		}

		gi.FreeFile(raw);
		return;
	}
}

/*
 * QUAKED misc_text_caption (0.5 0.5 0.5) (0 0 0) (0 0 0)
 *
 * Infinity: show text from file.
 */
void
SP_misc_text_caption(edict_t *self)
{
	if (deathmatch->value || !self || !self->message)
	{
		G_FreeEdict(self);
		return;
	}

	self->s.modelindex = 0;
	self->solid = SOLID_NOT;
	self->use = misc_text_caption_use;
	gi.linkentity(self);
}

void
misc_rain_touch(edict_t *self, edict_t *other, const cplane_t *plane,
		const csurface_t *surf)
{
	G_FreeEdict(self);
}

/*
 * Spawns a single raindrop entity with randomized position and downward velocity.
 */
static void
ThrowRainDropGib(edict_t *self)
{
	edict_t *ent;
	vec3_t point;

	VectorCopy(self->s.origin, point);

	/* If inside solid, remove source */
	if (gi.pointcontents(point) & MASK_SOLID)
	{
		G_FreeEdict(self);
		return;
	}

	ent = G_Spawn();
	ent->owner = self;
	ent->movetype = MOVETYPE_TOSS;
	ent->solid = SOLID_NOT;
	ent->touch = misc_rain_touch;

	VectorCopy(self->s.origin, ent->s.origin);

	/* Randomize X/Y slightly */
	ent->s.origin[0] -= frandk() * 256 - 128;
	ent->s.origin[1] -= frandk() * 256 - 128;
	ent->s.origin[2] -= 2.0f;

	/* Give downward velocity */
	ent->velocity[2] -= frandk() * 64 + 128;

	ent->s.modelindex = gi.modelindex("models/objects/rain/tris.md2");

	ent->think = G_FreeEdict;
	ent->classname = "rain";
	ent->nextthink = level.time + 2.0f;

	gi.linkentity(ent);
}

/*
 * Periodic update for rain source: plays ambient sound and spawns raindrops.
 */
void
misc_rain_think(edict_t *self)
{
	/* Occasionally play ambient rain sound */
	if ((randk() & 1) == 0)
	{
		char name[MAX_OSPATH];
		int soundindex;

		/* Pick one of several ambient rain sounds */
		snprintf(name, sizeof(name), "world/amb%i.wav", (randk() % 4) + 1);
		soundindex = gi.soundindex(name);

		gi.positioned_sound(self->s.origin, self, CHAN_AUTO, soundindex, 1.0, ATTN_NORM, 0);
	}

	/* Spawn a raindrop gib */
	ThrowRainDropGib(self);

	self->think = misc_rain_think;
	self->nextthink = level.time + FRAMETIME;
}

/*
 * QUAKED misc_rain (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: misc_rain entities.
 */
void
SP_misc_rain(edict_t *self)
{
	/* Disable in deathmatch/coop */
	if (deathmatch->value || coop->value)
	{
		G_FreeEdict(self);
		return;
	}

	/* Check if origin is inside solid contents */
	if (gi.pointcontents(self->s.origin) & MASK_SOLID)
	{
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	self->s.modelindex = 0;

	self->think = misc_rain_think;
	self->nextthink = level.time + FRAMETIME;

	gi.linkentity(self);
}

/* Drip sound effect thinker */
void
misc_drip_touch(edict_t *self, edict_t *other, const cplane_t *plane,
		const csurface_t *surf)
{
	if (!self->s.skinnum)
	{
		float timeofs;

		timeofs = frandk();

		if (frandk() < 0.28f)
		{
			gi.sound(self, CHAN_AUTO, gi.soundindex("world/h2odrip.wav"), 1, ATTN_NORM, timeofs);
		}
		else
		{
			gi.sound(self, CHAN_AUTO, gi.soundindex("world/h2odpsph.wav"), 1, ATTN_NORM, timeofs);
		}
	}

	G_FreeEdict(self);
}

/* Spawn a drip effect entity */
static void
misc_drip_effect(edict_t *self)
{
	edict_t *ent;

	if (gi.pointcontents(self->s.origin) & MASK_WATER)
	{
		G_FreeEdict(self);
		return;
	}

	ent = G_Spawn();
	ent->owner = self;
	ent->movetype = MOVETYPE_TOSS;
	ent->solid = SOLID_NOT;
	ent->touch = misc_drip_touch;

	VectorCopy(self->s.origin, ent->s.origin);

	/* Randomize position slightly */
	ent->s.origin[0] -= frandk() * 16 - 8;
	ent->s.origin[1] -= frandk() * 16 - 8;

	ent->s.modelindex = gi.modelindex("models/objects/drip/tris.md2");

	self->s.skinnum = randk() % 3;

	ent->s.origin[2] -= 5.0f;
	ent->think = G_FreeEdict;
	ent->classname = "drip";
	ent->nextthink = level.time + 2.0f;

	gi.linkentity(ent);
}

/* Thinker for drip source */
void
misc_drip_think(edict_t *self)
{
	if (gi.pointcontents(self->s.origin) & MASK_WATER)
	{
		G_FreeEdict(self);
		return;
	}

	misc_drip_effect(self);
	self->nextthink = level.time + 1.0f + (frandk() * 2.0f);
}

/*
 * QUAKED misc_drip (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: misc_drip entities.
 */
void
SP_misc_drip(edict_t *self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	self->think = misc_drip_think;
	self->nextthink = level.time + 1.0f + (frandk() * 2.0f);

	gi.linkentity(self);
}

/*
 * QUAKED misc_lavaball (0 .5 .8) (-8 -8 -8) (8 8 8) NO_EXPLODE
 *
 * Lava Balls. Shamelessly copied from Quake 1, like N64 guys
 * probably did too.
 */
#define SPAWNFLAG_LAVABALL_NO_EXPLODE 1

void
fire_fly_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane,
		const csurface_t *surf /* unused */)
{
	if (self->spawnflags & SPAWNFLAG_LAVABALL_NO_EXPLODE)
	{
		G_FreeEdict(self);
		return;
	}

	if (other->takedamage)
	{
		T_Damage(other, self, self, vec3_origin, self->s.origin, vec3_origin,
			20, 0, DAMAGE_NO, MOD_EXPLOSIVE);
	}

	if (gi.pointcontents(self->s.origin) & CONTENTS_LAVA)
	{
		G_FreeEdict(self);
	}
	else
	{
		BecomeExplosion1(self);
	}
}

void
fire_fly_think(edict_t *self)
{
	edict_t *fireball = G_Spawn();
	fireball->s.effects = EF_ROCKET | EF_GIB; /* ReRelease EF_FIREBALL */
	fireball->s.renderfx = RF_MINLIGHT;
	fireball->solid = SOLID_BBOX;
	fireball->movetype = MOVETYPE_TOSS;
	fireball->clipmask = MASK_SHOT;
	fireball->velocity[0] = crandom() * 50;
	fireball->velocity[1] = crandom() * 50;
	VectorSet(fireball->avelocity, crandom() * 360, crandom() * 360, crandom() * 360);
	fireball->velocity[2] = (self->speed * 1.75f) + (random() * 200);
	fireball->classname = "fireball";
	gi.setmodel(fireball, "models/objects/gibs/sm_meat/tris.md2");
	VectorCopy(self->s.origin, fireball->s.origin);
	fireball->nextthink = level.time + 5;
	fireball->think = G_FreeEdict;
	fireball->touch = fire_fly_touch;
	fireball->spawnflags = self->spawnflags;
	gi.linkentity(fireball);
	self->nextthink = level.time + 5.0 * random(); /* 5 seconds */
}

void
SP_misc_lavaball(edict_t *self)
{
	self->classname = "fireball";
	self->nextthink = level.time + 5.0 * random(); /* 5 seconds */
	self->think = fire_fly_think;
	if (!self->speed)
	{
		self->speed = 185;
	}
}

void
SP_info_landmark(edict_t* self)
{
	VectorCopy(self->s.origin, self->absmin);
	VectorCopy(self->s.origin, self->absmax);
}

void
misc_player_mannequin_use(edict_t * self, edict_t * other, edict_t * activator)
{
	int firstframe, lastframe;
	const char *animname = NULL;

	self->monsterinfo.aiflags |= AI_TARGET_ANGER;
	self->enemy = activator;

	switch ( self->count )
	{
		case GESTURE_FLIP_OFF:
			animname = "flipoff";
			firstframe = FRAME_flip01;
			lastframe = FRAME_flip12;
			break;
		case GESTURE_SALUTE:
			animname = "salute";
			firstframe = FRAME_salute01;
			lastframe = FRAME_salute11;
			break;
		case GESTURE_TAUNT:
			animname = "taunt";
			firstframe = FRAME_taunt01;
			lastframe = FRAME_taunt17;
			break;
		case GESTURE_WAVE:
			animname = "wave";
			firstframe = FRAME_wave01;
			lastframe = FRAME_wave11;
			break;
		case GESTURE_POINT:
		default:
			animname = "point";
			firstframe = FRAME_point01;
			lastframe = FRAME_point12;
			break;
	}

	lastframe -= firstframe;
	M_SetAnimGroupFrameValues(self, animname, &firstframe, &lastframe, 0);
	lastframe += firstframe;

	self->s.frame = firstframe;
	self->monsterinfo.nextframe = lastframe;
}

void
misc_player_mannequin_think(edict_t * self)
{
	if (self->last_sound_time <= level.time)
	{
		int firstframe = FRAME_stand01, lastframe = FRAME_stand40;

		lastframe -= firstframe;
		M_SetAnimGroupFrameValues(self, "stand", &firstframe, &lastframe, 0);
		lastframe += firstframe;

		self->s.frame++;

		if ((self->monsterinfo.aiflags & AI_TARGET_ANGER) == 0)
		{
			if (self->s.frame > lastframe)
			{
				self->s.frame = firstframe;
			}
		}
		else
		{
			if (self->s.frame > self->monsterinfo.nextframe)
			{
				self->s.frame = firstframe;
				self->monsterinfo.aiflags &= ~AI_TARGET_ANGER;
				self->enemy = NULL;
			}
		}

		self->last_sound_time = level.time + FRAMETIME;
	}

	if (self->enemy)
	{
		vec3_t vec;

		VectorSubtract(self->enemy->s.origin, self->s.origin, vec);
		self->ideal_yaw = vectoyaw(vec);
		M_ChangeYaw(self);
	}

	self->nextthink = level.time + FRAMETIME;
}

static void
SetupMannequinModel(edict_t * self, int modelType, const char *weapon, const char *skin)
{
	const char *model_name = NULL;
	const char *default_skin = NULL;

	switch (modelType)
	{
		case 1:
			{
				self->s.skinnum = (MAX_CLIENTS - 1);
				model_name = "female";
				default_skin = "venus";
				break;
			}

		case 2:
			{
				self->s.skinnum = (MAX_CLIENTS - 2);
				model_name = "male";
				default_skin = "rampage";
				break;
			}

		case 3:
			{
				self->s.skinnum = (MAX_CLIENTS - 3);
				model_name = "cyborg";
				default_skin = "oni911";
				break;
			}

		default:
			{
				self->s.skinnum = (MAX_CLIENTS - 1);
				model_name = "female";
				default_skin = "venus";
				break;
			}
	}

	if (model_name)
	{
		char line[MAX_QPATH] = {0};

		snprintf(line, sizeof(line), "players/%s/tris.md2", model_name);
		self->model = ED_NewString(line, true, TAG_LEVEL);

		if (weapon)
		{
			snprintf(line, sizeof(line), "players/%s/%s.md2", model_name, weapon);
		}
		else
		{
			snprintf(line, sizeof(line), "players/%s/w_hyperblaster.md2", model_name);
		}
		self->s.modelindex2 = gi.modelindex(line);

		if (skin)
		{
			snprintf(line, sizeof(line), "%s/%s", model_name, skin);
		}
		else
		{
			snprintf(line, sizeof(line), "%s/%s", model_name, default_skin);
		}
		gi.configstring(CS_PLAYERSKINS + self->s.skinnum, line);
	}
}

/*
 * QUAKED misc_player_mannequin (1.0 1.0 0.0) (-32 -32 -32) (32 32 32)
 * Creates a player mannequin that stands around.
 *
 * NOTE: this is currently very limited, and only allows one unique model
 * from each of the three player model types.
 *
 *
 * "distance"		- Sets the type of gesture mannequin when use when triggered
 * "height"		- Sets the type of model to use ( valid numbers: 1 - 3 )
 * "goals"		- Name of the weapon to use.
 * "image"		- Name of the player skin to use.
 * "radius"		- How much to scale the model in-game
 */
void
SP_misc_player_mannequin(edict_t * self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	if (!st.effects)
	{
		self->s.effects = 0;
	}

	if (!st.renderfx)
	{
		self->s.renderfx = RF_MINLIGHT;
	}

	VectorSet(self->mins, -16, -16, -24);
	VectorSet(self->maxs, 16, 16, 32);
	self->yaw_speed = 30;
	self->ideal_yaw = 0;
	self->last_sound_time = level.time + FRAMETIME;
	self->s.modelindex = CUSTOM_PLAYER_MODEL;
	self->count = st.distance;

	SetupMannequinModel(self, st.height, st.goals, st.image);

	VectorSet(self->rrs.scale, 1.0f, 1.0f, 1.0f);
	if (ai_model_scale->value > 0.0f)
	{
		VectorSet(self->rrs.scale,
			ai_model_scale->value, ai_model_scale->value, ai_model_scale->value);
	}
	else if (st.radius > 0.0f)
	{
		VectorSet(self->rrs.scale,
			st.radius, st.radius, st.radius);
	}

	monster_sync_scale_mins_maxs(self);

	self->think = misc_player_mannequin_think;
	self->nextthink = level.time + FRAMETIME;

	if (self->targetname)
	{
		self->use = misc_player_mannequin_use;
	}

	gi.linkentity(self);
}

/*
 * QUAKED misc_model (1 0 0) (-8 -8 -8) (8 8 8)
 */
void SP_misc_model(edict_t *ent)
{
	gi.setmodel(ent, ent->model);
	gi.linkentity(ent);
}

/*
 * QUAKED npc_timeminder (0 1 0) (-8 -8 -8) (8 8 8)
 *
 * Anachronox: Save menu open.
 */
void
touch_npc_timeminder(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	gi.AddCommandString("menu_savegame\n");
}

void
SP_npc_timeminder(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	self->touch = touch_npc_timeminder;
	self->monsterinfo.action = "idle";
	self->think = object_think;

	self->nextthink = level.time + FRAMETIME;

	gi.linkentity(self);
}
