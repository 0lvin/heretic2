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
 * Level functions. Platforms, buttons, dooors and so on.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "common/h2rand.h"
#include "header/g_defaultmessagehandler.h"
#include "monster/stats/stats.h"
#include "header/buoy.h"

#define SPAWNFLAG_ROTATING_START_ON 1
#define SPAWNFLAG_ROTATING_REVERSE 2
#define SPAWNFLAG_ROTATING_X_AXIS 4
#define SPAWNFLAG_ROTATING_Y_AXIS 8
#define SPAWNFLAG_ROTATING_TOUCH_PAIN 16
#define SPAWNFLAG_ROTATING_STOP 32
#define SPAWNFLAG_ROTATING_ANIMATED 64
#define SPAWNFLAG_ROTATING_ANIMATED_FAST 128
/* ReRelease has 0x00010000 */
#define SPAWNFLAG_ROTATING_ACCEL 8192
#define SPAWNFLAG_WATER_SMART 2
#define SPAWNFLAG_TIMER_START_ON 1
#define SPAWNFLAG_CONVEYOR_START_ON 1
#define SPAWNFLAG_CONVEYOR_TOGGLE 2

#define PLAT_LOW_TRIGGER 1
#define PLAT2_TOGGLE 2
#define PLAT2_TOP 4
#define PLAT2_TRIGGER_TOP 8
#define PLAT2_TRIGGER_BOTTOM 16
#define PLAT2_BOX_LIFT 32

#define DOOR_START_OPEN 1
#define DOOR_REVERSE 2
#define DOOR_CRUSHER 4
#define DOOR_NOMONSTER 8
#define DOOR_ANIMATED 16
#define DOOR_TOGGLE 32
#define DOOR_ANIMATED_FAST 64
#define DOOR_X_AXIS 64
#define DOOR_Y_AXIS 128
#define DOOR_INACTIVE 8192
#define DOOR_SAFE_OPEN 0x20000

#define AccelerationDistance(target, rate) (target * ((target / rate) + 1) / 2)

#define PLAT2_CALLED 1
#define PLAT2_MOVING 2
#define PLAT2_WAITING 4

#define TRAIN_START_ON 1
#define TRAIN_TOGGLE 2
#define TRAIN_BLOCK_STOPS 4
#define TRAIN_FIX_OFFSET 16
#define TRAIN_USE_ORIGIN 32

#define SECRET_ALWAYS_SHOOT 1
#define SECRET_1ST_LEFT 2
#define SECRET_1ST_DOWN 4

void door_secret_move1(edict_t *self);
void door_secret_move2(edict_t *self);
void door_secret_move3(edict_t *self);
void door_secret_move4(edict_t *self);
void door_secret_move5(edict_t *self);
void door_secret_move6(edict_t *self);
void door_secret_done(edict_t *self);

void train_next(edict_t *self);
static void door_go_up(edict_t *self, edict_t *activator);
void door_go_down(edict_t *self);
void plat2_go_down(edict_t *ent);
void plat2_go_up(edict_t *ent);
static void plat2_spawn_danger_area(edict_t *ent);
static void plat2_kill_danger_area(const edict_t *ent);
void Think_AccelMove(edict_t *ent);
void plat_go_down(edict_t *ent);

void ED_CallSpawn(edict_t *ent);
void TrainAngleMove_Calc(edict_t *self,edict_t *targ,vec3_t dest);
int MG_SetFirstBuoy(edict_t *self);
qboolean MG_MonsterAttemptTeleport(edict_t *self, vec3_t destination, qboolean ignoreLOS);
buoy_t	*find_next_buoy(edict_t *self, int sb_id, int fb_id);
void door_sounds(edict_t *ent);

#define	DSF_SWINGAWAY		0x00002000//8192

typedef enum MonsterSpawnerID_e
{
	MS_NOTHING = 0,
	MS_RAT,
	MS_PLAGUEELF,
	MS_SPREADER,
	MS_GORGON,
	MS_CHKROKTK,
	MS_TCHEKRIK_MALE,
	MS_TCHEKRIK_FEMALE,
	MS_TCHEKRIK_MOTHERS,
	MS_HIGH_PRIESTESS,
	MS_OGLE,
	MS_SERAPH_OVERLORD,
	MS_SERAPH_GUARD,
	MS_ASSASSIN,
	MS_MORCALAVIN,
	MS_DRANOR,
	MS_SIDHE_GUARD,
	MS_SIERNAN,
	MS_SSITHRA_SCOUT,
	MS_SSITHRA_VICTIM,
	MS_MSSITHRA,
	MS_HARPY,
	MS_FISH,
	MS_CHICKEN,
	MS_SSITHRA,
	MS_GKROKON,
	MS_RAT_GIANT,
	MS_PALACE_PLAGUE_GUARD,
	MS_INVISIBLE_PALACE_PLAGUE_GUARD,
	MS_MAX
} MonsterSpawnerID_t;

typedef enum DoorSoundID_e
{
	DS_NONE = 0,
	DS_GENERIC,
	DS_HEAVYSTONE,
	DS_SWINGARM,
	DS_SWINGBRIDGE,
	DS_MEDIUMWOOD,
	DS_HUGEWOOD,
	DS_MEDIUMSTONE,
	DS_LARGESTONE,
	DS_MEDIUMMETAL,
	DS_FASTSLIDING,
	DS_METALSLIDING,
	DS_HUGESTONE,
	DS_HUGEELEVATOR,
	DS_CRANEWAREHOUSE,
	DS_HAMMERPUMP,
	DS_METALTABLE,
	DS_LABTABLE,
	DS_PISTON,
	DS_CLANG,
	DS_UNDERWATER,
	DS_BAM,
	DS_MAX
} DoorSoundID_t;

struct
{
	char	*name;
} MonsterSpawnerClassname [] =
{
	{"monster_nothing"},
	{"monster_rat"},	// MS_RAT
	{"monster_plagueElf"},	// MS_PLAGUEELF
	{"monster_spreader"},	// MS_SPREADER
	{"monster_gorgon"},	// MS_GORGON
	{"monster_rat"},	// MS_CHKROKTK
	{"monster_tcheckrik_male"},	// TCHEKRIK_MALE
	{"monster_tcheckrik_female"},	// TCHEKRIK_FEMALE
	{"monster_plagueElf"},	// TCHEKRIK_MOTHERS
	{"monster_highPriestess"},	// HIGH_PRIESTESS
	{"monster_ogle"},	// MS_OGLE
	{"monster_seraph_overlord"},	// MS_SERAPH_OVERLORD
	{"monster_seraph_guard"},	// MS_SERAPH_GUARD
	{"monster_assassin"},	// MS_ASSASSIN
	{"monster_morcalavin"},	// MS_MORCALAVIN
	{"character_dranor"},	// MS_DRANOR
	{"monster_plagueElf"},	// MS_SIDHE_GUARD
	{"character_siernan1"},	// MS_SIERNAN
	{"character_ssithra_scout"},	// MS_SSITHRA_SCOUT
	{"character_ssithra_victim"},	// MS_SSITHRA_VICTIM
	{"monster_mssithra"},	// MS_MSSITHRA
	{"monster_harpy"},	// MS_HARPY
	{"monster_fish"},	// MS_FISH
	{"monster_chicken"},	// MS_CHICKEN
	{"monster_ssithra"},	// MS_SSITHRA
	{"monster_gkrokon"},	// MS_GKROKON
	{"monster_rat_giant"},	// MS_RAT_GIANT
	{"monster_palace_plague_guard"},	//MS_PALACE_PLAGUE_GUARD,
	{"monster_palace_plague_guard_invisible"},	//MS_INVISIBLE_PALACE_PLAGUE_GUARD,
};

int CIDForSpawnerStyle[MS_MAX] =
{
	CID_NONE,
	CID_RAT,
	CID_PLAGUEELF,
	CID_SPREADER,
	CID_GORGON,
	CID_GKROKON,
	CID_TCHECKRIK,
	CID_TCHECKRIK,
	CID_MOTHER,
	CID_HIGHPRIESTESS,
	CID_OGLE,
	CID_SERAPH_OVERLORD,
	CID_SERAPH_GUARD,
	CID_ASSASSIN,
	CID_MORK,
	CID_DRANOR,
	CID_PLAGUEELF,
	CID_C_SIERNAN1,
	CID_SSITHRA_SCOUT,
	CID_SSITHRA_VICTIM,
	CID_MSSITHRA,
	CID_HARPY,
	CID_FISH,
	CID_CHICKEN,
	CID_SSITHRA,
	CID_GKROKON,
	CID_RAT,
	CID_PLAGUEELF,
	CID_PLAGUEELF,
};

/*
 * =========================================================
 *
 * PLATS
 *
 * movement options:
 *
 * linear
 * smooth start, hard stop
 * smooth start, smooth stop
 *
 * start
 * end
 * acceleration
 * speed
 * deceleration
 * begin sound
 * end sound
 * target fired when reaching end
 * wait at end
 *
 * object characteristics that use move segments
 * ---------------------------------------------
 * movetype_push, or movetype_stop
 * action when touched
 * action when blocked
 * action when used
 *  disabled?
 * auto trigger spawning
 *
 *
 * =========================================================
 */

/* Support routines for movement (changes in origin using velocity) */

void
Move_Done(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorClear(ent->velocity);

	ent->think = NULL;

	if (ent->moveinfo.endfunc)
	{
		ent->moveinfo.endfunc(ent);
	}
}

void
Move_Final(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorScale(ent->moveinfo.dir,
			ent->moveinfo.remaining_distance / FRAMETIME,
			ent->velocity);

	ent->think = Move_Done;
	ent->nextthink = level.time + FRAMETIME;
}

void
Move_Begin(edict_t *ent)
{
	float frames;

	if (!ent)
	{
		return;
	}

	if ((ent->moveinfo.speed * FRAMETIME) >= ent->moveinfo.remaining_distance)
	{
		Move_Final(ent);
		return;
	}

	VectorScale(ent->moveinfo.dir, ent->moveinfo.speed, ent->velocity);
	frames = floor(
			(ent->moveinfo.remaining_distance /
			 ent->moveinfo.speed) / FRAMETIME);
	ent->moveinfo.remaining_distance -= frames * ent->moveinfo.speed *
										FRAMETIME;
	ent->nextthink = level.time + (frames * FRAMETIME);
	ent->think = Move_Final;
}

void
Move_Calc(edict_t *ent, vec3_t dest, void (*func)(edict_t *))
{
	if (!ent || !func)
	{
		return;
	}

	VectorClear(ent->velocity);
	VectorSubtract(dest, ent->s.origin, ent->moveinfo.dir);
	ent->moveinfo.remaining_distance = VectorNormalize(ent->moveinfo.dir);
	ent->moveinfo.endfunc = func;

	if ((ent->moveinfo.speed == ent->moveinfo.accel) &&
		(ent->moveinfo.speed == ent->moveinfo.decel))
	{
		if (level.current_entity ==
			((ent->flags & FL_TEAMSLAVE) ? ent->teammaster : ent))
		{
			Move_Begin(ent);
		}
		else
		{
			ent->nextthink = level.time + FRAMETIME;
			ent->think = Move_Begin;
		}
	}
	else
	{
		/* accelerative */
		ent->moveinfo.current_speed = 0;
		ent->think = Think_AccelMove;
		ent->nextthink = level.time + FRAMETIME;
	}
}

/*
 * Support routines for angular movement
 * (changes in angle using avelocity)
 */
void
AngleMove_Done(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorClear(ent->avelocity);

	ent->think = NULL;

	if (ent->moveinfo.endfunc)
	{
		ent->moveinfo.endfunc(ent);
	}
}

void
AngleMove_Final(edict_t *ent)
{
	vec3_t move;

	if (!ent)
	{
		return;
	}

	if (ent->moveinfo.state == STATE_UP)
	{
		VectorSubtract(ent->moveinfo.end_angles, ent->s.angles, move);
	}
	else
	{
		VectorSubtract(ent->moveinfo.start_angles, ent->s.angles, move);
	}

	VectorScale(move, 1.0 / FRAMETIME, ent->avelocity);

	ent->think = AngleMove_Done;
	ent->nextthink = level.time + FRAMETIME;
}

void
AngleMove_Begin(edict_t *ent)
{
	vec3_t destdelta;
	float len;
	float traveltime;
	float frames;

	if (!ent)
	{
		return;
	}

	/* set destdelta to the vector needed to move */
	if (ent->moveinfo.state == STATE_UP)
	{
		VectorSubtract(ent->moveinfo.end_angles, ent->s.angles, destdelta);
	}
	else
	{
		VectorSubtract(ent->moveinfo.start_angles, ent->s.angles, destdelta);
	}

	/* calculate length of vector */
	len = VectorLength(destdelta);

	/* divide by speed to get time to reach dest */
	traveltime = len / ent->moveinfo.speed;

	if (traveltime < FRAMETIME)
	{
		AngleMove_Final(ent);
		return;
	}

	frames = floor(traveltime / FRAMETIME);

	/* scale the destdelta vector by the time spent traveling to get velocity */
	VectorScale(destdelta, 1.0 / traveltime, ent->avelocity);

	/* set nextthink to trigger a think when dest is reached */
	ent->nextthink = level.time + frames * FRAMETIME;
	ent->think = AngleMove_Final;
}

//
// Support routines for angular movement of trains (changes in angle using avelocity)
//

void
TrainAngleMove_Calc(edict_t *self, edict_t *ent, vec3_t dest)
{
	float	len;
	float	traveltime;
	float	holdtime;
	vec3_t	angles;

	VectorClear(self->avelocity);

	if (!ent)
	{
		return;
	}

	if (Vec3IsZero(ent->s.angles))
	{
		return;
	}

	// Put angles into wacky order (required)
	angles[0] = ent->s.angles[1];
	angles[1] = ent->s.angles[2];
	angles[2] = ent->s.angles[0];

	// length to travel
	len = VectorSeparation (self->s.origin, dest);
	// divide by speed to get time to reach dest
	traveltime = (len / self->moveinfo.speed) + self->moveinfo.wait;

	if (traveltime < FRAMETIME)
	{
		VectorScale (angles, 1.0 / FRAMETIME, self->avelocity);
		VectorAdd(self->s.angles, angles, self->moveinfo.end_angles);
		return;
	}

	// scale the destdelta vector by the time spent traveling to get velocity
	// .95 is used because we want the train to change angles a little slow, that
	// way it never over shoots the angle it should be at. In train_next the final
	// angle is set using en_angles.
	holdtime =  0.97 / traveltime;
	VectorScale (angles, holdtime, self->avelocity);

	VectorAdd(self->s.angles, angles, self->moveinfo.end_angles);
}

static void
AngleMove_Calc(edict_t *ent, void (*func)(edict_t *))
{
	if (!ent || !func)
	{
		return;
	}

	VectorClear(ent->avelocity);
	ent->moveinfo.endfunc = func;

	if (level.current_entity ==
		((ent->flags & FL_TEAMSLAVE) ? ent->teammaster : ent))
	{
		AngleMove_Begin(ent);
	}
	else
	{
		ent->nextthink = level.time + FRAMETIME;
		ent->think = AngleMove_Begin;
	}
}

/*
 * The team has completed a frame of movement, so
 * change the speed for the next frame
 */

static void
plat_CalcAcceleratedMove(moveinfo_t *moveinfo)
{
	float accel_dist;
	float decel_dist;

	if (!moveinfo)
	{
		return;
	}

	moveinfo->move_speed = moveinfo->speed;

	if (moveinfo->remaining_distance < moveinfo->accel)
	{
		moveinfo->current_speed = moveinfo->remaining_distance;
		return;
	}

	accel_dist = AccelerationDistance(moveinfo->speed, moveinfo->accel);
	decel_dist = AccelerationDistance(moveinfo->speed, moveinfo->decel);

	if ((moveinfo->remaining_distance - accel_dist - decel_dist) < 0)
	{
		float f;

		f =
			(moveinfo->accel +
			 moveinfo->decel) / (moveinfo->accel * moveinfo->decel);
		moveinfo->move_speed =
			(-2 +
			 sqrt(4 - 4 * f * (-2 * moveinfo->remaining_distance))) / (2 * f);
		decel_dist = AccelerationDistance(moveinfo->move_speed, moveinfo->decel);
	}

	moveinfo->decel_distance = decel_dist;
}

static void
plat_Accelerate(moveinfo_t *moveinfo)
{
	if (!moveinfo)
	{
		return;
	}

	/* are we decelerating? */
	if (moveinfo->remaining_distance <= moveinfo->decel_distance)
	{
		if (moveinfo->remaining_distance < moveinfo->decel_distance)
		{
			if (moveinfo->next_speed)
			{
				moveinfo->current_speed = moveinfo->next_speed;
				moveinfo->next_speed = 0;
				return;
			}

			if (moveinfo->current_speed > moveinfo->decel)
			{
				moveinfo->current_speed -= moveinfo->decel;
			}
		}

		return;
	}

	/* are we at full speed and need to start decelerating during this move? */
	if (moveinfo->current_speed == moveinfo->move_speed)
	{
		if ((moveinfo->remaining_distance - moveinfo->current_speed) <
			moveinfo->decel_distance)
		{
			float p1_distance;
			float p2_distance;
			float distance;

			if (!moveinfo->move_speed)
			{
				return;
			}

			p1_distance = moveinfo->remaining_distance -
						  moveinfo->decel_distance;
			p2_distance = moveinfo->move_speed *
						  (1.0 - (p1_distance / moveinfo->move_speed));
			distance = p1_distance + p2_distance;
			if (!distance)
			{
				return;
			}

			moveinfo->current_speed = moveinfo->move_speed;
			moveinfo->next_speed = moveinfo->move_speed - moveinfo->decel *
								   (p2_distance / distance);
			return;
		}
	}

	/* are we accelerating? */
	if (moveinfo->current_speed < moveinfo->speed)
	{
		float old_speed;
		float p1_distance;
		float p1_speed;
		float p2_distance;
		float distance;

		old_speed = moveinfo->current_speed;

		/* figure simple acceleration up to move_speed */
		moveinfo->current_speed += moveinfo->accel;

		if (moveinfo->current_speed > moveinfo->speed)
		{
			moveinfo->current_speed = moveinfo->speed;
		}

		/* are we accelerating throughout this entire move? */
		if ((moveinfo->remaining_distance - moveinfo->current_speed) >=
			moveinfo->decel_distance)
		{
			return;
		}

		/* during this move we will accelrate from current_speed to move_speed
		   and cross over the decel_distance; figure the average speed for the
		   entire move */
		p1_distance = moveinfo->remaining_distance - moveinfo->decel_distance;
		p1_speed = (old_speed + moveinfo->move_speed) / 2.0;
		p2_distance = moveinfo->move_speed * (1.0 - (p1_distance / p1_speed));
		distance = p1_distance + p2_distance;
		moveinfo->current_speed =
			(p1_speed *
			 (p1_distance /
		 distance)) + (moveinfo->move_speed * (p2_distance / distance));
		moveinfo->next_speed = moveinfo->move_speed - moveinfo->decel *
							   (p2_distance / distance);
		return;
	}

	/* we are at constant velocity (move_speed) */
	return;
}

/*
 * The team has completed a frame of movement,
 * so change the speed for the next frame
 */
void
Think_AccelMove(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->moveinfo.remaining_distance -= ent->moveinfo.current_speed;

	if (ent->moveinfo.current_speed == 0) /* starting or blocked */
	{
		plat_CalcAcceleratedMove(&ent->moveinfo);
	}

	plat_Accelerate(&ent->moveinfo);

	/* will the entire move complete on next frame? */
	if (ent->moveinfo.remaining_distance <= ent->moveinfo.current_speed)
	{
		Move_Final(ent);
		return;
	}

	VectorScale(ent->moveinfo.dir, ent->moveinfo.current_speed * 10,
			ent->velocity);
	ent->nextthink = level.time + FRAMETIME;
	ent->think = Think_AccelMove;
}

/* ->moveinfo.endfunc = plat_hit_top; */
void
plat_hit_top(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_end)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_end, 1, ATTN_STATIC, 0);
		}

		ent->s.sound = 0;
	}

	ent->moveinfo.state = STATE_TOP;

	ent->think = plat_go_down;
	ent->nextthink = level.time + 3;
}

/* ->moveinfo.endfunc = plat_hit_bottom; */
void
plat_hit_bottom(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_end)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_end, 1, ATTN_STATIC, 0);
		}

		ent->s.sound = 0;
	}

	ent->moveinfo.state = STATE_BOTTOM;
}

void
plat_go_down(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_start)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		ent->s.sound = ent->moveinfo.sound_middle;
		ent->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
	}

	ent->moveinfo.state = STATE_DOWN;
	Move_Calc(ent, ent->moveinfo.end_origin, plat_hit_bottom);
}

/* ->moveinfo.endfunc = plat_go_up; */
void
plat_go_up(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_start)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		ent->s.sound = ent->moveinfo.sound_middle;
		ent->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
	}

	ent->moveinfo.state = STATE_UP;
	Move_Calc(ent, ent->moveinfo.start_origin, plat_hit_top);
}

void
plat_blocked(edict_t *self, edict_t *other)
{
	if (!self || !other)
	{
		return;
	}

	if ((other->svflags & SVF_MONSTER) && (!other->client) && !(other->svflags & SVF_MONSTER))
	{
		/* give it a chance to go away on its own terms (like gibs) */
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, 3000, 1, DAMAGE_AVOID_ARMOR, MOD_CRUSH);

		/* if it's still there, nuke it */
		if (other->health > 0)
		{
			BecomeDebris(other);
		}

		return;
	}

	if (self->spawnflags & DOOR_CRUSHER)
	{
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, self->dmg * 10, 1, 0, MOD_CRUSH);
		return;
	}

	T_Damage(other, self, self, vec3_origin, other->s.origin,
			vec3_origin, self->dmg, 1, 0, MOD_CRUSH);

	if (self->moveinfo.state == STATE_UP)
	{
		plat_go_down(self);
	}
	else if (self->moveinfo.state == STATE_DOWN)
	{
		plat_go_up(self);
	}
}

void
Use_Plat(edict_t *ent, edict_t *other, edict_t *activator /* unused */)
{
	if (!ent || !other)
	{
		return;
	}

	if (ent->think)
	{
		return; /* already down wait_and_change*/
	}

	plat_go_down(ent);
}

void
wait_and_change_think(edict_t* ent)
{
	void (*afterwaitfunc)(edict_t *) = ent->moveinfo.endfunc;
	ent->moveinfo.endfunc = NULL;

	if (afterwaitfunc)
	{
		afterwaitfunc(ent);
	}
}

/*
 * In coop mode, this waits for coop_elevator_delay seconds
 * before calling afterwaitfunc(ent); otherwise it just calls
 * afterwaitfunc(ent);
 */
static void
wait_and_change(edict_t* ent, void (*afterwaitfunc)(edict_t *))
{
	float waittime = coop_elevator_delay->value;

	if (coop->value && waittime > 0.0f)
	{
		if (ent->nextthink == 0)
		{
			ent->moveinfo.endfunc = afterwaitfunc;
			ent->think = wait_and_change_think;
			ent->nextthink = level.time + waittime;
		}
	}
	else if (afterwaitfunc)
	{
		afterwaitfunc(ent);
	}
}

void
Touch_Plat_Center(edict_t *ent, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!ent || !other)
	{
		return;
	}

	if (!other->client)
	{
		return;
	}

	if (other->health <= 0)
	{
		return;
	}

	ent = ent->enemy; /* now point at the plat, not the trigger */

	if (ent->moveinfo.state == STATE_BOTTOM)
	{
		wait_and_change(ent, plat_go_up);
	}
	else if (ent->moveinfo.state == STATE_TOP)
	{
		/* the player is still on the plat, so delay going down */
		ent->nextthink = level.time + 1;
	}
}

static edict_t *
plat_spawn_inside_trigger(edict_t *ent)
{
	edict_t *trigger;
	vec3_t tmin, tmax;

	if (!ent)
	{
		return NULL;
	}

	/* middle trigger */
	trigger = G_Spawn();
	trigger->touch = Touch_Plat_Center;
	trigger->movetype = MOVETYPE_NONE;
	trigger->solid = SOLID_TRIGGER;
	trigger->enemy = ent;

	tmin[0] = ent->mins[0] + 25;
	tmin[1] = ent->mins[1] + 25;

	tmax[0] = ent->maxs[0] - 25;
	tmax[1] = ent->maxs[1] - 25;
	tmax[2] = ent->maxs[2] + 8;

	tmin[2] = tmax[2] - (ent->pos1[2] - ent->pos2[2] + st.lip);

	if (ent->spawnflags & PLAT_LOW_TRIGGER)
	{
		tmax[2] = tmin[2] + 8;
	}

	if (tmax[0] - tmin[0] <= 0)
	{
		tmin[0] = (ent->mins[0] + ent->maxs[0]) * 0.5;
		tmax[0] = tmin[0] + 1;
	}

	if (tmax[1] - tmin[1] <= 0)
	{
		tmin[1] = (ent->mins[1] + ent->maxs[1]) * 0.5;
		tmax[1] = tmin[1] + 1;
	}

	VectorCopy(tmin, trigger->mins);
	VectorCopy(tmax, trigger->maxs);

	gi.linkentity(trigger);

	return trigger;
}

/*
 * QUAKED func_plat (0 .5 .8) ? PLAT_LOW_TRIGGER
 *
 * speed -> default 150
 *
 * Plats are always drawn in the extended position,
 * so they will light correctly.
 *
 * If the plat is the target of another trigger or button,
 * it will start out disabled in the extended position until
 * it is trigger, when it will lower and become a normal plat.
 *
 * "speed"	overrides default 200.
 * "accel"  overrides default 500
 * "lip"	overrides default 8 pixel lip
 *
 * If the "height" key is set, that will determine the amount
 * the plat moves, instead of being implicitly determoveinfoned
 * by the model's height.
 *
 * Set "sounds" to one of the following:
0)	silent
1)	generic door
2)	heavy stone door
3)  for swing arm on palace level
4)  for stone bridge in palace level
5)  small/medium wood door swinging
6)  large/huge wood door swinging
7)  medium sized stone/wood door sliding
8)  large stone/wood sliding door or portcullis
9)  average metal door swinging
10) Fast sliding doors
11) Hive, Metal, Multipaneled sliding
12) Huge stone door swinging
13) Medium/large elevator
14) Crane (warehouse)
15) hammerlike pump in oglemine1
16) sliding metal table in cloudlabs
17) lab table which rotates up to ceiling - cloublabs
18) piston sound
19) short, sharp metal clang
20) something going under water
21) the bam sound

*/
void
SP_func_plat(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorClear(ent->s.angles);
	ent->solid = SOLID_BSP;
	ent->movetype = MOVETYPE_PUSH;

	gi.setmodel(ent, ent->model);
	ent->clipmask = MASK_PLAYERSOLID;

	ent->blocked = plat_blocked;

	if (!ent->speed)
	{
		ent->speed = 20;
	}
	else
	{
		ent->speed *= 0.1;
	}

	if (!ent->accel)
	{
		ent->accel = 5;
	}
	else
	{
		ent->accel *= 0.1;
	}

	if (!ent->decel)
	{
		ent->decel = 5;
	}
	else
	{
		ent->decel *= 0.1;
	}

	/* Added to kill things it's being blocked by */
	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	if (!st.lip)
	{
		st.lip = 8;
	}

	/* pos1 is the top position, pos2 is the bottom */
	VectorCopy(ent->s.origin, ent->pos1);
	VectorCopy(ent->s.origin, ent->pos2);

	if (st.height)
	{
		ent->pos2[2] -= st.height;
	}
	else
	{
		ent->pos2[2] -= (ent->maxs[2] - ent->mins[2]) - st.lip;
	}

	ent->use = Use_Plat;

	if (ent->targetname)
	{
		ent->moveinfo.state = STATE_UP;
	}
	else
	{
		VectorCopy(ent->pos2, ent->s.origin);
		ent->moveinfo.state = STATE_BOTTOM;
	}

	ent->moveinfo.speed = ent->speed;
	ent->moveinfo.accel = ent->accel;
	ent->moveinfo.decel = ent->decel;
	ent->moveinfo.wait = ent->wait;
	VectorCopy(ent->pos1, ent->moveinfo.start_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.start_angles);
	VectorCopy(ent->pos2, ent->moveinfo.end_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.end_angles);

	VectorSubtract(ent->maxs, ent->mins, ent->s.bmodel_origin);
	Vec3ScaleAssign(0.5, ent->s.bmodel_origin);
	VectorAdd(ent->mins, ent->s.bmodel_origin, ent->s.bmodel_origin);

	door_sounds(ent);

	gi.linkentity(ent);

	plat_spawn_inside_trigger(ent);	// the "start moving" trigger

}

static void
plat2_spawn_danger_area(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	vec3_t mins, maxs;

	VectorCopy(ent->mins, mins);
	VectorCopy(ent->maxs, maxs);
	maxs[2] = ent->mins[2] + 64;

	SpawnBadArea(mins, maxs, 0, ent);
}

static void
plat2_kill_danger_area(const edict_t *ent)
{
	edict_t *t;

	if (!ent)
	{
		return;
	}

	t = NULL;

	while ((t = G_Find(t, FOFS(classname), "bad_area")))
	{
		if (t->owner == ent)
		{
			G_FreeEdict(t);
		}
	}
}

static void
plat2_hit_top(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_end)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE, ent->moveinfo.sound_end,
					1, ATTN_STATIC, 0);
		}

		ent->s.sound = 0;
	}

	ent->moveinfo.state = STATE_TOP;

	if (ent->plat2flags & PLAT2_CALLED)
	{
		ent->plat2flags = PLAT2_WAITING;

		if (!(ent->spawnflags & PLAT2_TOGGLE))
		{
			ent->think = plat2_go_down;
			ent->nextthink = level.time + 5.0;
		}

		if (deathmatch->value)
		{
			ent->last_move_time = level.time - 1.0;
		}
		else
		{
			ent->last_move_time = level.time - 2.0;
		}
	}
	else if (!(ent->spawnflags & PLAT2_TOP) &&
			 !(ent->spawnflags & PLAT2_TOGGLE))
	{
		ent->plat2flags = 0;
		ent->think = plat2_go_down;
		ent->nextthink = level.time + 2.0;
		ent->last_move_time = level.time;
	}
	else
	{
		ent->plat2flags = 0;
		ent->last_move_time = level.time;
	}

	G_UseTargets(ent, ent);
}

static void
plat2_hit_bottom(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_end)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_end, 1,
					ATTN_STATIC, 0);
		}

		ent->s.sound = 0;
	}

	ent->moveinfo.state = STATE_BOTTOM;

	if (ent->plat2flags & PLAT2_CALLED)
	{
		ent->plat2flags = PLAT2_WAITING;

		if (!(ent->spawnflags & PLAT2_TOGGLE))
		{
			ent->think = plat2_go_up;
			ent->nextthink = level.time + 5.0;
		}

		if (deathmatch->value)
		{
			ent->last_move_time = level.time - 1.0;
		}
		else
		{
			ent->last_move_time = level.time - 2.0;
		}
	}
	else if ((ent->spawnflags & PLAT2_TOP) && !(ent->spawnflags & PLAT2_TOGGLE))
	{
		ent->plat2flags = 0;
		ent->think = plat2_go_up;
		ent->nextthink = level.time + 2.0;
		ent->last_move_time = level.time;
	}
	else
	{
		ent->plat2flags = 0;
		ent->last_move_time = level.time;
	}

	plat2_kill_danger_area(ent);
	G_UseTargets(ent, ent);
}

void
plat2_go_down(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_start)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		ent->s.sound = ent->moveinfo.sound_middle;
	}

	ent->moveinfo.state = STATE_DOWN;
	ent->plat2flags |= PLAT2_MOVING;

	Move_Calc(ent, ent->moveinfo.end_origin, plat2_hit_bottom);
}

void
plat2_go_up(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!(ent->flags & FL_TEAMSLAVE))
	{
		if (ent->moveinfo.sound_start)
		{
			gi.sound(ent, CHAN_NO_PHS_ADD + CHAN_VOICE,
					ent->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		ent->s.sound = ent->moveinfo.sound_middle;
	}

	ent->moveinfo.state = STATE_UP;
	ent->plat2flags |= PLAT2_MOVING;

	plat2_spawn_danger_area(ent);

	Move_Calc(ent, ent->moveinfo.start_origin, plat2_hit_top);
}

static void
plat2_operate(edict_t *ent, const edict_t *other)
{
	float pauseTime, platCenter;
	const edict_t *trigger;
	int otherState;

	if (!ent || !other)
	{
		return;
	}

	trigger = ent;
	ent = ent->enemy; /* now point at the plat, not the trigger */

	if (ent->plat2flags & PLAT2_MOVING)
	{
		return;
	}

	if ((ent->last_move_time + 2) > level.time)
	{
		return;
	}

	platCenter = (trigger->absmin[2] + trigger->absmax[2]) / 2;

	if (ent->moveinfo.state == STATE_TOP)
	{
		otherState = STATE_TOP;

		if (ent->spawnflags & PLAT2_BOX_LIFT)
		{
			if (platCenter > other->s.origin[2])
			{
				otherState = STATE_BOTTOM;
			}
		}
		else
		{
			if (trigger->absmax[2] > other->s.origin[2])
			{
				otherState = STATE_BOTTOM;
			}
		}
	}
	else
	{
		otherState = STATE_BOTTOM;

		if (other->s.origin[2] > platCenter)
		{
			otherState = STATE_TOP;
		}
	}

	ent->plat2flags = PLAT2_MOVING;

	if (deathmatch->value)
	{
		pauseTime = 0.3;
	}
	else
	{
		pauseTime = 0.5;
	}

	if (ent->moveinfo.state != otherState)
	{
		ent->plat2flags |= PLAT2_CALLED;
		pauseTime = 0.1;
	}

	ent->last_move_time = level.time;

	if (ent->moveinfo.state == STATE_BOTTOM)
	{
		ent->think = plat2_go_up;
		ent->nextthink = level.time + pauseTime;
	}
	else
	{
		ent->think = plat2_go_down;
		ent->nextthink = level.time + pauseTime;
	}
}

void
Touch_Plat_Center2(edict_t *ent, edict_t *other,
		const cplane_t *plane /* unused */, const csurface_t *surf /* unused */)
{
	if (!ent || !other)
	{
		return;
	}

	/* this requires monsters to actively trigger plats, not just step on them. */
	if (other->health <= 0)
	{
		return;
	}

	/* don't let non-monsters activate plat2s */
	if ((!(other->svflags & SVF_MONSTER)) && (!other->client))
	{
		return;
	}

	plat2_operate(ent, other);
}

void
plat2_blocked(edict_t *self, edict_t *other)
{
	if (!self || !other)
	{
		return;
	}

	if (!(other->svflags & SVF_MONSTER) && (!other->client))
	{
		/* give it a chance to go away on it's own terms (like gibs) */
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, 100000, 1, 0, MOD_CRUSH);

		/* if it's still there, nuke it */
		if (other->inuse)
		{
			BecomeExplosion1(other);
		}

		return;
	}

	/* gib dead things */
	if (other->health < 1)
	{
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, 100, 1, 0, MOD_CRUSH);
	}

	T_Damage(other, self, self, vec3_origin, other->s.origin,
			vec3_origin, self->dmg, 1, 0, MOD_CRUSH);

	if (self->moveinfo.state == STATE_UP)
	{
		plat2_go_down(self);
	}
	else if (self->moveinfo.state == STATE_DOWN)
	{
		plat2_go_up(self);
	}
}

void
Use_Plat2(edict_t *ent, edict_t *other /* unused */,
		edict_t *activator)
{
	edict_t *trigger;
	int i;

	if (!ent || !activator)
	{
		return;
	}

	if (ent->moveinfo.state > STATE_BOTTOM)
	{
		return;
	}

	if ((ent->last_move_time + 2) > level.time)
	{
		return;
	}

	for (i = 1, trigger = g_edicts + 1; i < globals.num_edicts; i++, trigger++)
	{
		if (!trigger->inuse)
		{
			continue;
		}

		if (trigger->touch == Touch_Plat_Center2)
		{
			if (trigger->enemy == ent)
			{
				plat2_operate(trigger, activator);
				return;
			}
		}
	}
}

void
plat2_activate(edict_t *ent, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	edict_t *trigger;

	if (!ent)
	{
		return;
	}

	ent->use = Use_Plat2;
	trigger = plat_spawn_inside_trigger(ent); /* the "start moving" trigger */

	trigger->maxs[0] += 10;
	trigger->maxs[1] += 10;
	trigger->mins[0] -= 10;
	trigger->mins[1] -= 10;

	gi.linkentity(trigger);

	trigger->touch = Touch_Plat_Center2; /* Override trigger touch function */

	plat2_go_down(ent);
}

/* QUAKED func_plat2 (0 .5 .8) ? PLAT_LOW_TRIGGER PLAT2_TOGGLE PLAT2_TOP PLAT2_TRIGGER_TOP PLAT2_TRIGGER_BOTTOM BOX_LIFT
 * speed default 150
 *
 * PLAT_LOW_TRIGGER - creates a short trigger field at the bottom
 * PLAT2_TOGGLE - plat will not return to default position.
 * PLAT2_TOP - plat's default position will the the top.
 * PLAT2_TRIGGER_TOP - plat will trigger it's targets each time it hits top
 * PLAT2_TRIGGER_BOTTOM - plat will trigger it's targets each time it hits bottom
 * BOX_LIFT - this indicates that the lift is a box, rather than just a platform
 *
 * Plats are always drawn in the extended position, so they will light correctly.
 *
 * If the plat is the target of another trigger or button, it will start out
 * disabled in the extended position until it is trigger, when it will lower
 * and become a normal plat.
 *
 * "speed"	overrides default 200.
 * "accel" overrides default 500
 * "lip"	no default
 *
 * If the "height" key is set, that will determine the amount the plat moves,
 *  instead of being implicitly determoveinfoned by the model's height.
 *
 */
void
SP_func_plat2(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorClear(ent->s.angles);
	ent->solid = SOLID_BSP;
	ent->movetype = MOVETYPE_PUSH;

	gi.setmodel(ent, ent->model);

	ent->blocked = plat2_blocked;

	if (!ent->speed)
	{
		ent->speed = 20;
	}
	else
	{
		ent->speed *= 0.1;
	}

	if (!ent->accel)
	{
		ent->accel = 5;
	}
	else
	{
		ent->accel *= 0.1;
	}

	if (!ent->decel)
	{
		ent->decel = 5;
	}
	else
	{
		ent->decel *= 0.1;
	}

	if (deathmatch->value)
	{
		ent->speed *= 2;
		ent->accel *= 2;
		ent->decel *= 2;
	}

	/* Added to kill things it's being blocked by */
	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	/* pos1 is the top position, pos2 is the bottom */
	VectorCopy(ent->s.origin, ent->pos1);
	VectorCopy(ent->s.origin, ent->pos2);

	if (st.height)
	{
		ent->pos2[2] -= (st.height - st.lip);
	}
	else
	{
		ent->pos2[2] -= (ent->maxs[2] - ent->mins[2]) - st.lip;
	}

	ent->moveinfo.state = STATE_TOP;

	if (ent->targetname)
	{
		ent->use = plat2_activate;
	}
	else
	{
		edict_t *trigger;

		ent->use = Use_Plat2;

		trigger = plat_spawn_inside_trigger(ent); /* the "start moving" trigger */

		trigger->maxs[0] += 10;
		trigger->maxs[1] += 10;
		trigger->mins[0] -= 10;
		trigger->mins[1] -= 10;

		gi.linkentity(trigger);
		trigger->touch = Touch_Plat_Center2; /* Override trigger touch function */

		if (!(ent->spawnflags & PLAT2_TOP))
		{
			VectorCopy(ent->pos2, ent->s.origin);
			ent->moveinfo.state = STATE_BOTTOM;
		}
	}

	gi.linkentity(ent);

	ent->moveinfo.speed = ent->speed;
	ent->moveinfo.accel = ent->accel;
	ent->moveinfo.decel = ent->decel;
	ent->moveinfo.wait = ent->wait;
	VectorCopy(ent->pos1, ent->moveinfo.start_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.start_angles);
	VectorCopy(ent->pos2, ent->moveinfo.end_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.end_angles);

	ent->moveinfo.sound_start = gi.soundindex("plats/pt1_strt.wav");
	ent->moveinfo.sound_middle = gi.soundindex("plats/pt1_mid.wav");
	ent->moveinfo.sound_end = gi.soundindex("plats/pt1_end.wav");
}

/* ==================================================================== */

/*
 * QUAKED func_rotating (0 .5 .8) ? START_ON REVERSE X_AXIS Y_AXIS TOUCH_PAIN STOP ANIMATED ANIMATED_FAST EAST MED HARD DM COOP ACCEL
 *
 * You need to have an origin brush as part of this entity.
 * The center of that brush will be the point around which it
 * is rotated. It will rotate around the Z axis by default.
 * You can check either the X_AXIS or Y_AXIS box to change that.
 *
 * func_rotating will use it's targets when it stops and starts.
 *
 * "speed" determines how fast it moves; default value is 100.
 * "dmg"   damage to inflict when blocked (2 default)
 * "accel" if specified, is how much the rotation speed will increase per .1sec.
 *
 * "sounds"
 * 0 -	silent
 * 1 -	generic rotate
 * 2 - huge wheel ogles push in cloudlabs
 * 3 - rock crusher which turns at end of conveyor on ogle2
 * 4 - 'spanking' paddles on gauntlet
 * --------SPAWNFLAGS------------
 * REVERSE will cause the it to rotate in the opposite direction.
 * STOP mean it will stop moving instead of pushing entities
 * ACCEL means it will accelerate to it's final speed and decelerate when shutting down.
 */
void
rotating_accel(edict_t *self)
{
	float current_speed;

	if (!self)
	{
		return;
	}

	current_speed = VectorLength(self->avelocity);

	if (current_speed >= (self->speed - self->accel)) /* done */
	{
		VectorScale(self->movedir, self->speed, self->avelocity);
		G_UseTargets(self, self);
	}
	else
	{
		current_speed += self->accel;
		VectorScale(self->movedir, current_speed, self->avelocity);
		self->think = rotating_accel;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
rotating_decel(edict_t *self)
{
	float current_speed;

	if (!self)
	{
		return;
	}

	current_speed = VectorLength(self->avelocity);

	if (current_speed <= self->decel) /* done */
	{
		VectorClear(self->avelocity);
		G_UseTargets(self, self);
		self->touch = NULL;
	}
	else
	{
		current_speed -= self->decel;
		VectorScale(self->movedir, current_speed, self->avelocity);
		self->think = rotating_decel;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
rotating_blocked(edict_t *self, edict_t *other)
{
	if (!self || !other)
	{
		return;
	}

	T_Damage(other, self, self, vec3_origin, other->s.origin,
			vec3_origin, self->dmg, 1, 0, MOD_CRUSH);
}

void
rotating_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (self->avelocity[0] || self->avelocity[1] || self->avelocity[2])
	{
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, self->dmg, 1, 0, MOD_CRUSH);
	}
}

void
rotating_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (!VectorCompare(self->avelocity, vec3_origin))
	{
		self->s.sound = 0;
		VectorClear(self->avelocity);
		self->touch = NULL;
	}
	else
	{
		self->s.sound = self->moveinfo.sound_middle;
		self->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
		VectorScale(self->movedir, self->speed, self->avelocity);

		if (self->spawnflags & 16)
		{
			self->touch = rotating_touch;
		}
	}
}

static void
FuncRotate_Deactivate(edict_t *self, G_Message_t *msg)
{
	VectorClear(self->velocity);
	VectorClear(self->avelocity);
}

static void
FuncRotate_Activate(edict_t *self, G_Message_t *msg)
{
	self->use(self,NULL,NULL);
	gi.linkentity(self);
}

void
FuncRotateStaticsInit()
{
	classStatics[CID_FUNC_ROTATE].msgReceivers[MSG_SUSPEND] = FuncRotate_Deactivate;
	classStatics[CID_FUNC_ROTATE].msgReceivers[MSG_UNSUSPEND] = FuncRotate_Activate;
}

static void
FuncDoor_Deactivate(edict_t *self, G_Message_t *msg)
{
	VectorClear(self->velocity);
	VectorClear(self->avelocity);
}

static void
FuncDoor_Activate(edict_t *self, G_Message_t *msg)
{
	self->use(self,NULL,NULL);
	gi.linkentity(self);
}

void
FuncDoorStaticsInit()
{
	classStatics[CID_FUNC_DOOR].msgReceivers[MSG_SUSPEND] = FuncRotate_Deactivate;
	classStatics[CID_FUNC_DOOR].msgReceivers[MSG_UNSUSPEND] = FuncRotate_Activate;
}

static void
rotate_sounds(edict_t *ent)
{
	if (ent->sounds == 0)
	{
		ent->moveinfo.sound_start = 0;
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
	}
	else if (ent->sounds == 1)
	{
		ent->moveinfo.sound_middle = gi.soundindex("doors/stoneloop.wav");
	}
	else if (ent->sounds == 2)
	{
		ent->moveinfo.sound_middle = gi.soundindex("objects/hugewheel.wav");
	}
	else if (ent->sounds == 3)
	{
		ent->moveinfo.sound_middle = gi.soundindex("objects/pizzawheel.wav");
	}
	else if (ent->sounds == 4)
	{
		ent->moveinfo.sound_start = gi.soundindex("objects/spankers.wav");
	}
	else
	{
		ent->moveinfo.sound_start = 0;
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
	}
}

void
SP_func_rotating(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->solid = SOLID_BSP;

	if (ent->spawnflags & SPAWNFLAG_ROTATING_STOP)
	{
		ent->movetype = MOVETYPE_STOP;
	}
	else
	{
		ent->movetype = MOVETYPE_PUSH;
	}

	ent->msgHandler = DefaultMsgHandler;
	ent->classID = CID_FUNC_ROTATE;
	rotate_sounds(ent);

	/* set the axis of rotation */
	VectorClear(ent->movedir);

	if (ent->spawnflags & SPAWNFLAG_ROTATING_X_AXIS)
	{
		ent->movedir[2] = 1.0;
	}
	else if (ent->spawnflags & SPAWNFLAG_ROTATING_Y_AXIS)
	{
		ent->movedir[0] = 1.0;
	}
	else /* Z_AXIS */
	{
		ent->movedir[1] = 1.0;
	}

	/* check for reverse rotation */
	if (ent->spawnflags & SPAWNFLAG_ROTATING_REVERSE)
	{
		VectorNegate(ent->movedir, ent->movedir);
	}

	if (!ent->speed)
	{
		ent->speed = 100;
	}

	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	ent->use = rotating_use;

	if (ent->dmg)
	{
		ent->blocked = rotating_blocked;
	}

	if (ent->spawnflags & SPAWNFLAG_ROTATING_START_ON)
	{
		ent->use(ent, NULL, NULL);
	}

	if (ent->spawnflags & SPAWNFLAG_ROTATING_ANIMATED)
	{
		ent->s.effects |= EF_ANIM_ALL;
	}

	if (ent->spawnflags & SPAWNFLAG_ROTATING_ANIMATED_FAST)
	{
		ent->s.effects |= EF_ANIM_ALLFAST;
	}

	if (ent->spawnflags & 256) // Because of a mixup in flags
		ent->spawnflags |= 4;

	VectorSubtract(ent->maxs, ent->mins, ent->s.bmodel_origin);
	Vec3ScaleAssign(0.5, ent->s.bmodel_origin);
	VectorAdd(ent->mins, ent->s.bmodel_origin, ent->s.bmodel_origin);

	gi.setmodel(ent, ent->model);
	gi.linkentity(ent);
}

/* ==================================================================== */

/* BUTTONS */

/*
 * QUAKED func_button (0 .5 .8) ?
 *
 * When a button is touched, it moves some distance
 * in the direction of it's angle, triggers all of it's
 * targets, waits some time, then returns to it's original
 * position where it can be triggered again.
 *
 * "angle"		determines the opening direction
 * "target"	    all entities with a matching targetname will be used
 * "speed"		override the default 40 speed
 * "wait"		override the default 1 second wait (-1 = never return)
 * "lip"		override the default 4 pixel lip remaining at end of move
 * "health"	    if set, the button must be killed instead of touched
 * "sounds"
 *    1) silent
 *    2) steam metal
 *    3) wooden clunk
 *    4) metallic click
 *    5) in-out
 */
/* ->moveinfo.endfunc = button_done; */
void
button_done(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->moveinfo.state = STATE_BOTTOM;

	if (!self->bmodel_anim.enabled)
	{
		// if (level.is_n64)
		{
			self->s.frame = 0;
		}
#if 0
		else
		{
			self->s.effects &= ~EF_ANIM23;
		}
		self->s.effects |= EF_ANIM01;
#endif
	}
	else
	{
		self->bmodel_anim.alternate = false;
	}
}

void
button_return(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->moveinfo.state = STATE_DOWN;

	Move_Calc(self, self->moveinfo.start_origin, button_done);

	self->s.frame = 0;

	if (self->health)
	{
		self->takedamage = DAMAGE_YES;
	}
}

/* ->moveinfo.endfunc = button_wait; */
void
button_wait(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->moveinfo.state = STATE_TOP;

	if (!self->bmodel_anim.enabled)
	{
#if 0
		self->s.effects &= ~EF_ANIM01;
		if (level.is_n64)
		{
			self->s.frame = 2;
		}
		else
		{
			self->s.effects |= EF_ANIM23;
		}
#endif
	}
	else
	{
		self->bmodel_anim.alternate = true;
	}

	G_UseTargets(self, self->activator);
	self->s.frame = 1;

	if (self->moveinfo.wait >= 0)
	{
		self->nextthink = level.time + self->moveinfo.wait;
		self->think = button_return;
	}
}

static void
button_fire(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if ((self->moveinfo.state == STATE_UP) ||
		(self->moveinfo.state == STATE_TOP))
	{
		return;
	}

	self->moveinfo.state = STATE_UP;

	if (self->moveinfo.sound_start && !(self->flags & FL_TEAMSLAVE))
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
				self->moveinfo.sound_start,
				1, ATTN_STATIC, 0);
	}

	Move_Calc(self, self->moveinfo.end_origin, button_wait);
}

void
button_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	self->activator = activator;
	button_fire(self);
}

void
button_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (!other->client)
	{
		return;
	}

	if (other->health <= 0)
	{
		return;
	}

	self->activator = other;
	button_fire(self);
}

void
button_killed(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unsued */,
		int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self || !attacker)
	{
		return;
	}

	self->activator = attacker;
	self->health = self->max_health;
	self->takedamage = DAMAGE_NO;
	button_fire(self);
}

void button_fire(edict_t *self);

static void
button_killed2(edict_t *self, G_Message_t *msg)
{
	self->activator = self->enemy;
	button_fire (self);
	self->health = self->max_health;

}

void
ButtonStaticsInit()
{
	classStatics[CID_BUTTON].msgReceivers[MSG_DEATH] = button_killed2;
}

static void
button_sounds(edict_t *self)
{
	if (self->sounds == 1)
		self->moveinfo.sound_start = gi.soundindex("doors/basicbutton.wav");
	else if (self->sounds == 2)
		self->moveinfo.sound_start = gi.soundindex("doors/clankybutton.wav");
	else if (self->sounds == 3)
		self->moveinfo.sound_start = gi.soundindex("doors/steambutton.wav");
}

static void
VectorAbs(const vec3_t in, vec3_t out)
{
	//assert(out != vec3_origin);

	out[0] = (float)Q_fabs(in[0]);
	out[1] = (float)Q_fabs(in[1]);
	out[2] = (float)Q_fabs(in[2]);
}

/*
 * QUAKED func_button (0 .5 .8) ? TOUCH
When a button is touched, it moves some distance in the direction of it's angle, triggers all of it's targets, waits some time, then returns to it's original position where it can be triggered again.

"angle"		determines the opening direction
"target"	all entities with a matching targetname will be used
"speed"		override the default 40 speed
"wait"		override the default 1 second wait (-1 = never return)
"lip"		override the default 4 pixel lip remaining at end of move
"health"	if set, the button must be killed instead of touched
"sounds"
0) silent
1) Basic Button
2) Clanky Button
3) Steam Button

--------SPAWNFLAGS--------
TOUCH - player can touch button to set it off
*/

void
SP_func_button(edict_t *ent)
{
	vec3_t abs_movedir;
	float dist;

	if (!ent)
	{
		return;
	}

	G_SetMovedir(ent->s.angles, ent->movedir);
	ent->movetype = MOVETYPE_STOP;
	ent->solid = SOLID_BSP;
	ent->takedamage = DAMAGE_NO;
	gi.setmodel(ent, ent->model);

	button_sounds(ent);

	if (!ent->speed)
	{
		ent->speed = 40;
	}

	if (!ent->accel)
	{
		ent->accel = ent->speed;
	}

	if (!ent->decel)
	{
		ent->decel = ent->speed;
	}

	if (!ent->wait)
	{
		ent->wait = 3;
	}

	if (!st.lip)
	{
		st.lip = 4;
	}

	VectorCopy(ent->s.origin, ent->pos1);
	VectorAbs(ent->movedir, abs_movedir);
	dist = DotProduct(abs_movedir, ent->size) - st.lip;
	VectorMA(ent->pos1, dist, ent->movedir, ent->pos2);

	ent->use = button_use;

	if (!ent->bmodel_anim.enabled)
	{
		// ent->s.effects |= EF_ANIM01;
	}

	if (ent->health)
	{
		ent->max_health = ent->health;
		ent->takedamage = DAMAGE_YES;
	}

	if ((! ent->targetname) || (ent->spawnflags & 1))
	{
		ent->touch = button_touch;
	}

	ent->moveinfo.state = STATE_BOTTOM;

	ent->moveinfo.speed = ent->speed;
	ent->moveinfo.accel = ent->accel;
	ent->moveinfo.decel = ent->decel;
	ent->moveinfo.wait = ent->wait;
	VectorCopy(ent->pos1, ent->moveinfo.start_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.start_angles);
	VectorCopy(ent->pos2, ent->moveinfo.end_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.end_angles);

	ent->msgHandler = DefaultMsgHandler;
	gi.linkentity(ent);
}

/* ==================================================================== */

/*
 * DOORS
 *
 * spawn a trigger surrounding the entire team
 * unless it is already targeted by another
 */

/*
 * QUAKED func_door (0 .5 .8) ? START_OPEN x CRUSHER NOMONSTER ANIMATED TOGGLE ANIMATED_FAST
 *
 * TOGGLE		wait in both the start and end states for a trigger event.
 * START_OPEN	the door to moves to its destination when spawned, and operate in reverse.
 *              It is used to temporarily or permanently close off an area when triggered
 *              (not useful for touch or takedamage doors).
 * NOMONSTER	monsters will not trigger this door
 *
 * "message"	is printed when the door is touched if it is a trigger door and it hasn't been fired yet
 * "angle"		determines the opening direction
 * "targetname" if set, no touch field will be spawned and a remote button or trigger field activates the door.
 * "health"	    if set, door must be shot open
 * "speed"		movement speed (100 default)
 * "wait"		wait before returning (3 default, -1 = never return)
 * "lip"		lip remaining at end of move (8 default)
 * "dmg"		damage to inflict when blocked (2 default)
 * "sounds"
 * 0)	silent
 * 1)	generic door
 * 2)	heavy stone door
 * 3)  for swing arm on palace level
 * 4)  for stone bridge in palace level
 * 5)  small/medium wood door swinging
 * 6)  large/huge wood door swinging
 * 7)  medium sized stone/wood door sliding
 * 8)  large stone/wood sliding door or portcullis
 * 9)  average metal door swinging
 * 10) Fast sliding doors
 * 11) Hive, Metal, Multipaneled sliding
 * 12) Huge stone door swinging
 * 13) Medium/large elevator
 * 14) Crane (warehouse)
 * 15) hammerlike pump in oglemine1
 * 16) sliding metal table in cloudlabs
 * 17) lab table which rotates up to ceiling - cloublabs
 * 18) piston sound
 * 19) short, sharp metal clang
 * 20) something going under water
 * 21) the bam sound
 */

static void
door_use_areaportals(const edict_t *self, qboolean open)
{
	edict_t *t = NULL;

	if (!self)
	{
		return;
	}

	if (!self->target)
	{
		return;
	}

	while ((t = G_Find(t, FOFS(targetname), self->target)))
	{
		if (Q_stricmp(t->classname, "func_areaportal") == 0)
		{
			gi.SetAreaPortalState(t->style, open);
		}
	}
}

/* ->moveinfo.endfunc = door_hit_top; */
void
door_hit_top(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_end)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_end, 1,
					ATTN_STATIC, 0);
		}

		self->s.sound = 0;
	}

	self->moveinfo.state = STATE_TOP;

	if (self->spawnflags & DOOR_TOGGLE)
	{
		return;
	}

	if (self->moveinfo.wait >= 0)
	{
		self->think = door_go_down;
		self->nextthink = level.time + self->moveinfo.wait;
	}
	else if (self->moveinfo.wait == -2)
	{
		self->think = door_go_down;
		self->nextthink = level.time + FRAMETIME;	// Next frame is soon enough to fire this off
	}

}

/* ->moveinfo.endfunc = door_hit_bottom; */
void
door_hit_bottom(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_end)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_end, 1,
					ATTN_STATIC, 0);
		}

		self->s.sound = 0;
	}

	self->moveinfo.state = STATE_BOTTOM;

	if (self->moveinfo.wait == -2)	// Endlessly cycle
	{
		door_go_up(self, NULL);
	}
	else
	{
		door_use_areaportals(self, false);
	}
}

void
door_go_down(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_start)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_start,
					1, ATTN_STATIC, 0);
		}

		self->s.sound = self->moveinfo.sound_middle;
		self->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
	}

	if (self->max_health)
	{
		self->takedamage = DAMAGE_YES;
		self->health = self->max_health;
	}

	self->moveinfo.state = STATE_DOWN;

	if (strcmp(self->classname, "func_door") == 0)
	{
		Move_Calc(self, self->moveinfo.start_origin, door_hit_bottom);
	}
	else if (strcmp(self->classname, "func_door_rotating") == 0)
	{
		AngleMove_Calc(self, door_hit_bottom);
	}
}

static void
door_go_up(edict_t *self, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.state == STATE_UP)
	{
		return; /* already going up */
	}

	if (self->moveinfo.state == STATE_TOP)
	{
		/* reset top wait time */
		if (self->moveinfo.wait >= 0)
		{
			self->nextthink = level.time + self->moveinfo.wait;
		}
		else if (self->moveinfo.wait == -2)
		{
			self->nextthink = level.time;
		}

		return;
	}

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_start)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		self->s.sound = self->moveinfo.sound_middle;
		self->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
	}

	self->moveinfo.state = STATE_UP;

	if (strcmp(self->classname, "func_door") == 0)
	{
		Move_Calc(self, self->moveinfo.end_origin, door_hit_top);
	}
	else if (strcmp(self->classname, "func_door_rotating") == 0)
	{
		AngleMove_Calc(self, door_hit_top);
	}

	G_UseTargets(self, activator);
	door_use_areaportals(self, true);
}

void
smart_water_go_up(edict_t *self)
{
	float distance;
	edict_t *lowestPlayer;
	edict_t *ent;
	float lowestPlayerPt;
	int i;

	if (!self)
	{
		return;
	}

	if (self->moveinfo.state == STATE_TOP)
	{
		/* reset top wait time */
		if (self->moveinfo.wait >= 0)
		{
			self->nextthink = level.time + self->moveinfo.wait;
		}

		return;
	}

	if (self->health)
	{
		if (self->absmax[2] >= self->health)
		{
			VectorClear(self->velocity);
			self->nextthink = 0;
			self->moveinfo.state = STATE_TOP;
			return;
		}
	}

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_start)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		self->s.sound = self->moveinfo.sound_middle;
	}

	/* find the lowest player point. */
	lowestPlayerPt = 999999;
	lowestPlayer = NULL;

	for (i = 0; i < game.maxclients; i++)
	{
		ent = &g_edicts[1 + i];

		/* don't count dead or unused player slots */
		if ((ent->inuse) && (ent->health > 0))
		{
			if (ent->absmin[2] < lowestPlayerPt)
			{
				lowestPlayerPt = ent->absmin[2];
				lowestPlayer = ent;
			}
		}
	}

	if (!lowestPlayer)
	{
		return;
	}

	distance = lowestPlayerPt - self->absmax[2];

	/* for the calculations, make sure we
	   intend to go up at least a little. */
	if (distance < self->accel)
	{
		distance = 100;
		self->moveinfo.speed = 5;
	}
	else
	{
		self->moveinfo.speed = distance / self->accel;
	}

	if (self->moveinfo.speed < 5)
	{
		self->moveinfo.speed = 5;
	}
	else if (self->moveinfo.speed > self->speed)
	{
		self->moveinfo.speed = self->speed;
	}

	/* should this allow any movement other than straight up? */
	VectorSet(self->moveinfo.dir, 0, 0, 1);
	VectorScale(self->moveinfo.dir, self->moveinfo.speed, self->velocity);
	self->moveinfo.remaining_distance = distance;

	if (self->moveinfo.state != STATE_UP)
	{
		G_UseTargets(self, lowestPlayer);
		door_use_areaportals(self, true);
		self->moveinfo.state = STATE_UP;
	}

	self->think = smart_water_go_up;
	self->nextthink = level.time + FRAMETIME;
}

/*
static qboolean smart_door_side_check (edict_t *self, edict_t *activator)

  By Dan Kramer, da Man.  Stolen wholesale from SoF (No Kill I, Rick!)

  Checks to see if a rotating door will get in activator's way when it opens
  */

static qboolean
smart_door_side_check(edict_t *self, edict_t *activator)
{
	vec3_t doorpoints[3], inplane[2], normal, toplayer;

	if (!activator)
	{
		return false;
	}

//		make a plane containing the origins of the origin brush, the door, and a point
//		which is the sum of movedir (slightly rearranged   (x, z, y)) and one of the others
	VectorCopy(self->s.origin, doorpoints[0]); // origin brush origin
	VectorAdd(self->s.origin, self->mins, doorpoints[1]);
	VectorMA(doorpoints[1], .5, self->size, doorpoints[1]); // door center
	doorpoints[2][0] = self->s.origin[0] + self->movedir[2];
	doorpoints[2][1] = self->s.origin[1] + self->movedir[0];
	doorpoints[2][2] = self->s.origin[2] + self->movedir[1]; // third point
	VectorSubtract(doorpoints[1],doorpoints[0],inplane[0]);
	VectorSubtract(doorpoints[2],doorpoints[0],inplane[1]);
	CrossProduct(inplane[0], inplane[1], normal);
	VectorSubtract(activator->s.origin, doorpoints[1], toplayer);
	if ( DotProduct(normal, toplayer) < 0 )
	{
		return true;
	}
	return false;
}

void
door_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	edict_t *ent;

	if (!self)
	{
		return;
	}

	if (Vec3IsZero(self->avelocity))
	{
		if (strcmp(self->classname, "func_door_rotating") == 0)
		{
			if (self->spawnflags & DSF_SWINGAWAY)
			{
				if (smart_door_side_check(self, activator))
				{
					VectorNegate(self->movedir, self->movedir);
					VectorNegate(self->moveinfo.end_angles, self->moveinfo.end_angles);
				}
			}
		}
	}

	if (self->flags & FL_TEAMSLAVE)
	{
		return;
	}

	if (self->spawnflags & DOOR_TOGGLE)
	{
		if ((self->moveinfo.state == STATE_UP) ||
			(self->moveinfo.state == STATE_TOP))
		{
			/* trigger all paired doors */
			for (ent = self; ent; ent = ent->teamchain)
			{
				ent->message = NULL;
				ent->touch = NULL;
				door_go_down(ent);
			}

			return;
		}
	}

	/* trigger all paired doors */
	for (ent = self; ent; ent = ent->teamchain)
	{
		ent->message = NULL;
		ent->touch = NULL;
		door_go_up(ent, activator);
	}
}

void
Touch_DoorTrigger(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (!self || !self->owner || !other)
	{
		return;
	}

	if (other->health <= 0)
	{
		return;
	}

	if (!(other->svflags & SVF_MONSTER) && (!other->client))
	{
		return;
	}

	if ((self->owner->spawnflags & DOOR_NOMONSTER) &&
		(other->svflags & SVF_MONSTER))
	{
		return;
	}

	if (level.time < self->touch_debounce_time)
	{
		return;
	}

	self->touch_debounce_time = level.time + 1.0;

	door_use(self->owner, other, other);
}

void
Think_CalcMoveSpeed(edict_t *self)
{
	edict_t *ent;
	float min;
	float time;

	if (!self)
	{
		return;
	}

	if (self->flags & FL_TEAMSLAVE)
	{
		self->think = NULL;
		return; /* only the team master does this */
	}

	/* find the smallest distance any member of the team will be moving */
	min = fabs(self->moveinfo.distance);

	for (ent = self->teamchain; ent; ent = ent->teamchain)
	{
		float dist;

		dist = fabs(ent->moveinfo.distance);

		if (dist < min)
		{
			min = dist;
		}
	}

	time = min / self->moveinfo.speed;

	/* adjust speeds so they will all complete at the same time */
	for (ent = self; ent; ent = ent->teamchain)
	{
		float newspeed;
		float ratio;

		newspeed = fabs(ent->moveinfo.distance) / time;
		ratio = newspeed / ent->moveinfo.speed;

		if (ent->moveinfo.accel == ent->moveinfo.speed)
		{
			ent->moveinfo.accel = newspeed;
		}
		else
		{
			ent->moveinfo.accel *= ratio;
		}

		if (ent->moveinfo.decel == ent->moveinfo.speed)
		{
			ent->moveinfo.decel = newspeed;
		}
		else
		{
			ent->moveinfo.decel *= ratio;
		}

		ent->moveinfo.speed = newspeed;
	}

	gi.linkentity(self);
	self->think = NULL;
}

void
Think_SpawnDoorTrigger(edict_t *ent)
{
	edict_t *other;
	vec3_t mins, maxs;

	if (!ent)
	{
		return;
	}

	ent->think = NULL;

	if (ent->flags & FL_TEAMSLAVE)
	{
		return; /* only the team leader spawns a trigger */
	}

	VectorCopy(ent->absmin, mins);
	VectorCopy(ent->absmax, maxs);

	for (other = ent->teamchain; other; other = other->teamchain)
	{
		AddPointToBounds(other->absmin, mins, maxs);
		AddPointToBounds(other->absmax, mins, maxs);
	}

	/* expand */
	mins[0] -= 60;
	mins[1] -= 60;
	maxs[0] += 60;
	maxs[1] += 60;

	other = G_Spawn();
	VectorCopy(mins, other->mins);
	VectorCopy(maxs, other->maxs);
	other->owner = ent;
	other->solid = SOLID_TRIGGER;
	other->movetype = MOVETYPE_NONE;
	other->touch = Touch_DoorTrigger;
	gi.linkentity(other);

	if (ent->spawnflags & DOOR_START_OPEN)
	{
		door_use_areaportals(ent, true);
	}

	Think_CalcMoveSpeed(ent);
}

void
door_blocked(edict_t *self, edict_t *other)
{
	edict_t *ent;

	if (!self || !other)
	{
		return;
	}

	if ((other->svflags & SVF_MONSTER) && !other->client && !(other->svflags & SVF_BOSS))
	{
		/* give it a chance to go away on it's own terms (like gibs) */
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, 3000, 1, DAMAGE_AVOID_ARMOR,MOD_CRUSH);

		/* if it's still there, nuke it */
		if (other->health > 0)
		{
			BecomeDebris(other);
		}

		return;
	}

	if (self->spawnflags & DOOR_CRUSHER)
	{
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, self->dmg * 10, 1, 0, MOD_CRUSH);
		return;
	}
	T_Damage (other, self, self, vec3_origin, other->s.origin, vec3_origin, self->dmg, 1, 0, MOD_CRUSH);

	/* if a door has a negative wait, it would never
	   come back if blocked, (unless -2) so let it just squash the
	   object to death real fast */
	if ((self->moveinfo.wait >= 0) || (self->moveinfo.wait == -2))
	{
		if (self->moveinfo.state == STATE_DOWN)
		{
			for (ent = self->teammaster; ent; ent = ent->teamchain)
			{
				door_go_up(ent, ent->activator);
			}
		}
		else
		{
			for (ent = self->teammaster; ent; ent = ent->teamchain)
			{
				door_go_down(ent);
			}
		}
	}
}

void
door_killed(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
		int damage /* unused */, const vec3_t point /* unused */)
{
	edict_t *ent;

	if (!self || !attacker)
	{
		return;
	}

	for (ent = self->teammaster; ent; ent = ent->teamchain)
	{
		ent->health = ent->max_health;
		ent->takedamage = DAMAGE_NO;
	}

	door_use(self->teammaster, attacker, attacker);
}

void
door_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	int sound_index;

	if (!self || !other)
	{
		return;
	}

	if (!other->client)
	{
		return;
	}

	if (level.time < self->touch_debounce_time)
	{
		return;
	}

	self->touch_debounce_time = level.time + 5.0;

	sound_index = gi.soundindex("misc/talk1.wav");
	gi.centerprintf(other, "%s", gi.LocalizationMessage(
		self->message, &sound_index));
	gi.sound(other, CHAN_AUTO, sound_index, 1, ATTN_NORM, 0);
}

void
door_sounds(edict_t *ent)
{
	switch((int)(ent->sounds))
	{
	case DS_NONE:
		ent->moveinfo.sound_start = 0;
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
		break;
	case DS_GENERIC:
		ent->moveinfo.sound_start = gi.soundindex("doors/gendoorstart.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = gi.soundindex("doors/gendoorstop.wav");
		break;
	case DS_HEAVYSTONE:
		ent->moveinfo.sound_start = gi.soundindex("doors/stonestart.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/stoneloop.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/stoneend.wav");
		break;
	case DS_SWINGARM:
		ent->moveinfo.sound_start = gi.soundindex("doors/bigcreak.wav");
		break;
	case DS_SWINGBRIDGE:
		ent->moveinfo.sound_start = gi.soundindex("doors/stoneloop.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = gi.soundindex("doors/stoneend.wav");
		break;
	case DS_MEDIUMWOOD:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk2.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/creak4.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/doorclose1.wav");
		break;
	case DS_HUGEWOOD:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk1.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/creak2.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/doorshut1.wav");
		break;
	case DS_MEDIUMSTONE:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk7.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/stndoor.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/thud7.wav");
		break;
	case DS_LARGESTONE:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk6.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/stoneloop.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/thud3.wav");
		break;
	case DS_MEDIUMMETAL:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk3.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/metal1.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/thud2.wav");
		break;
	case DS_FASTSLIDING:
		ent->moveinfo.sound_start = gi.soundindex("doors/fastdoor.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
		break;
	case DS_METALSLIDING:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk5.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = gi.soundindex("doors/thud2.wav");
		break;
	case DS_HUGESTONE:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk5.wav");
		ent->moveinfo.sound_middle = gi.soundindex("objects/creak2a.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/thud4.wav");
		break;
	case DS_HUGEELEVATOR:
		ent->moveinfo.sound_start = gi.soundindex("doors/elevatorstart.wav");
		ent->moveinfo.sound_middle = gi.soundindex("doors/elevatormove.wav");
		ent->moveinfo.sound_end = gi.soundindex("doors/elevatorstop.wav");
		break;
	case DS_CRANEWAREHOUSE:
		ent->moveinfo.sound_start = gi.soundindex("doors/kchunk6.wav");
		ent->moveinfo.sound_middle = gi.soundindex("objects/winch2.wav");
		ent->moveinfo.sound_end = gi.soundindex("objects/cratedown.wav");
		break;
	case DS_HAMMERPUMP:
		ent->moveinfo.sound_start = gi.soundindex("objects/oilpump.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
		break;
	case DS_METALTABLE:
		ent->moveinfo.sound_start = gi.soundindex("objects/slabslide.wav");
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
		break;
	case DS_LABTABLE:
		ent->moveinfo.sound_start = gi.soundindex("objects/globebottomstart.wav");
		ent->moveinfo.sound_end = gi.soundindex("objects/globebottomend.wav");
		break;
	case DS_PISTON:
		ent->moveinfo.sound_start = gi.soundindex("objects/piston.wav");
		break;
	case DS_CLANG:
		ent->moveinfo.sound_start = gi.soundindex("objects/klang.wav");
		break;
	case DS_UNDERWATER:
		ent->moveinfo.sound_start = gi.soundindex("objects/submerge.wav");
		break;
	case DS_BAM:
		ent->moveinfo.sound_start = gi.soundindex("objects/bam1.wav");
		break;
	default:
		ent->moveinfo.sound_start = 0;
		ent->moveinfo.sound_middle = 0;
		ent->moveinfo.sound_end = 0;
		break;
	}
}

void
SP_func_door(edict_t *ent)
{
	vec3_t abs_movedir;

	if (!ent)
	{
		return;
	}

	door_sounds(ent);

	G_SetMovedir(ent->s.angles, ent->movedir);
	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_BSP;
	gi.setmodel(ent, ent->model);

	ent->blocked = door_blocked;
	ent->use = door_use;

	ent->msgHandler = DefaultMsgHandler;
	ent->classID = CID_FUNC_DOOR;

	gi.linkentity(ent);

	if (!ent->speed)
		ent->speed = 100;
	if (!ent->accel)
	{
		ent->accel = ent->speed;
	}

	if (!ent->decel)
	{
		ent->decel = ent->speed;
	}

	if (!ent->wait)
	{
		ent->wait = 3;
	}

	if (!st.lip)
	{
		st.lip = 8;
	}

	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	/* calculate second position */
	VectorCopy(ent->s.origin, ent->pos1);
	VectorAbs(ent->movedir, abs_movedir);

	if (!st.height)
		ent->moveinfo.distance = DotProduct(abs_movedir, ent->size) - st.lip;
	else
		ent->moveinfo.distance = abs_movedir[0] * ent->size[0] + abs_movedir[1] * ent->size[1] + abs_movedir[2] * st.height;

	VectorMA(ent->pos1, ent->moveinfo.distance, ent->movedir, ent->pos2);

	/* if it starts open, switch the positions */
	if (ent->spawnflags & DOOR_START_OPEN)
	{
		VectorCopy(ent->pos2, ent->s.origin);
		VectorCopy(ent->pos1, ent->pos2);
		VectorCopy(ent->s.origin, ent->pos1);
	}

	ent->moveinfo.state = STATE_BOTTOM;

	if (ent->health)
	{
		ent->takedamage = DAMAGE_YES;
		ent->die = door_killed;
		ent->max_health = ent->health;
	}
	else if (ent->targetname && ent->message)
	{
		gi.soundindex("misc/talk.wav");
		ent->touch = door_touch;
	}

	ent->moveinfo.speed = ent->speed;
	ent->moveinfo.accel = ent->accel;
	ent->moveinfo.decel = ent->decel;
	ent->moveinfo.wait = ent->wait;
	VectorCopy(ent->pos1, ent->moveinfo.start_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.start_angles);
	VectorCopy(ent->pos2, ent->moveinfo.end_origin);
	VectorCopy(ent->s.angles, ent->moveinfo.end_angles);

	VectorSubtract(ent->maxs, ent->mins, ent->s.bmodel_origin);
	Vec3ScaleAssign(0.5, ent->s.bmodel_origin);
	VectorAdd(ent->mins, ent->s.bmodel_origin, ent->s.bmodel_origin);

	if (ent->spawnflags & DOOR_ANIMATED)
	{
		ent->s.effects |= EF_ANIM_ALL;
	}

	if (ent->spawnflags & DOOR_ANIMATED_FAST)
	{
		ent->s.effects |= EF_ANIM_ALLFAST;
	}

	/* to simplify logic elsewhere, make
	   non-teamed doors into a team of one */
	if (!ent->team)
	{
		ent->teammaster = ent;
	}

	ent->nextthink = level.time + FRAMETIME;

	if (ent->health || ent->targetname)
	{
		ent->think = Think_CalcMoveSpeed;
	}
	else
	{
		ent->think = Think_SpawnDoorTrigger;
	}
}

void
Door_Activate(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->use = NULL;

	if (self->health)
	{
		self->takedamage = DAMAGE_YES;
		self->die = door_killed;
		self->max_health = self->health;
	}

	if (self->health)
	{
		self->think = Think_CalcMoveSpeed;
	}
	else
	{
		self->think = Think_SpawnDoorTrigger;
	}

	self->nextthink = level.time + FRAMETIME;
}

/*
 * QUAKED func_door_rotating (0 .5 .8) ? START_OPEN REVERSE CRUSHER NOMONSTER ANIMATED TOGGLE X_AXIS Y_AXIS
 *
 * TOGGLE       causes the door to wait in both the start and end states for a trigger event.
 * START_OPEN	the door to moves to its destination when spawned, and operate in reverse.
 *              It is used to temporarily or permanently close off an area when triggered
 *              (not useful for touch or takedamage doors).
 * NOMONSTER	monsters will not trigger this door
 *
 * You need to have an origin brush as part of this entity.  The center of that brush will be
 * the point around which it is rotated. It will rotate around the Z axis by default.  You can
 * check either the X_AXIS or Y_AXIS box to change that.
 *
 * "distance" is how many degrees the door will be rotated.
 * "speed" determines how fast the door moves; default value is 100.
 *
 * REVERSE will cause the door to rotate in the opposite direction.
 *
 * "message"	is printed when the door is touched if it is a trigger door and it hasn't been fired yet
 * "angle"		determines the opening direction
 * "targetname" if set, no touch field will be spawned and a remote button or trigger field activates the door.
 * "health"	    if set, door must be shot open
 * "speed"		movement speed (100 default)
 * "wait"		wait before returning (3 default, -1 = never return)
 * "dmg"		damage to inflict when blocked (2 default)
 * "sounds"
0)	silent
1)	generic door
2)	heavy stone door
3)  for swing arm on palace level
4)  for stone bridge in palace level
5)  small/medium wood door swinging
6)  large/huge wood door swinging
7)  medium sized stone/wood door sliding
8)  large stone/wood sliding door or portcullis
9)  average metal door swinging
10) Fast sliding doors
11) Hive, Metal, Multipaneled sliding
12) Huge stone door swinging
13) Medium/large elevator
14) Crane (warehouse)
15) hammerlike pump in oglemine1
16) sliding metal table in cloudlabs
17) lab table which rotates up to ceiling - cloublabs
18) piston sound
19) short, sharp metal clang
20) something going under water
21) the bam sound
*/

void
SP_func_door_rotating(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	VectorClear(ent->s.angles);

	/* set the axis of rotation */
	VectorClear(ent->movedir);

	if (ent->spawnflags & DOOR_X_AXIS)
	{
		ent->movedir[2] = 1.0;
	}
	else if (ent->spawnflags & DOOR_Y_AXIS)
	{
		ent->movedir[0] = 1.0;
	}
	else /* Z_AXIS */
	{
		ent->movedir[1] = 1.0;
	}

	/* check for reverse rotation */
	if (ent->spawnflags & DOOR_REVERSE)
	{
		VectorNegate(ent->movedir, ent->movedir);
	}

	if (!st.distance)
	{
		gi.dprintf("%s at %s with no distance set\n", ent->classname,
				vtos(ent->s.origin));
		st.distance = 90;
	}

	gi.linkentity(ent);

	VectorCopy(ent->s.angles, ent->pos1);
	VectorMA(ent->s.angles, st.distance, ent->movedir, ent->pos2);
	ent->moveinfo.distance = st.distance;

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_BSP;
	gi.setmodel(ent, ent->model);

	ent->blocked = door_blocked;
	ent->use = door_use;

	if (!ent->speed)
	{
		ent->speed = 100;
	}

	if (!ent->accel)
	{
		ent->accel = ent->speed;
	}

	if (!ent->decel)
	{
		ent->decel = ent->speed;
	}

	if (!ent->wait)
	{
		ent->wait = 3;
	}

	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	door_sounds(ent);

	/* if it starts open, switch the positions */
	if (ent->spawnflags & DOOR_START_OPEN)
	{
		VectorCopy(ent->pos2, ent->s.angles);
		VectorCopy(ent->pos1, ent->pos2);
		VectorCopy(ent->s.angles, ent->pos1);
		VectorNegate(ent->movedir, ent->movedir);
	}

	if (ent->health)
	{
		ent->takedamage = DAMAGE_YES;
		ent->die = door_killed;
		ent->max_health = ent->health;
	}

	if (ent->targetname && ent->message)
	{
		gi.soundindex("misc/talk.wav");
		ent->touch = door_touch;
	}

	ent->moveinfo.state = STATE_BOTTOM;
	ent->moveinfo.speed = ent->speed;
	ent->moveinfo.accel = ent->accel;
	ent->moveinfo.decel = ent->decel;
	ent->moveinfo.wait = ent->wait;
	VectorCopy(ent->s.origin, ent->moveinfo.start_origin);
	VectorCopy(ent->pos1, ent->moveinfo.start_angles);
	VectorCopy(ent->s.origin, ent->moveinfo.end_origin);
	VectorCopy(ent->pos2, ent->moveinfo.end_angles);

	VectorSubtract(ent->maxs, ent->mins, ent->s.bmodel_origin);
	Vec3ScaleAssign(0.5, ent->s.bmodel_origin);
	VectorAdd(ent->mins, ent->s.bmodel_origin, ent->s.bmodel_origin);

	if (ent->spawnflags & 16)
		ent->s.effects |= EF_ANIM_ALL;

	ent->nextthink = level.time + FRAMETIME;
	if (ent->health || ent->targetname)
	{
		ent->think = Think_CalcMoveSpeed;
	}
	else
	{
		ent->think = Think_SpawnDoorTrigger;
	}
}


/* ==================================================================== */

/*
 * QUAKED func_water (0 .5 .8) ? START_OPEN
 *
 * func_water is a moveable water brush.  It must be targeted to operate.
 * Use a non-water texture at your own risk.
 *
 * START_OPEN causes the water to move to its destination when spawned
 *             and operate in reverse.
 *
 * "angle"		determines the opening direction (up or down only)
 * "speed"		movement speed (25 default)
 * "wait"		wait before returning (-1 default, -1 = TOGGLE)
 * "lip"		lip remaining at end of move (0 default)
 * "sounds"	    (yes, these need to be changed)
 *    0)	no sound
 *    1)	water
 *    2)	lava
 */
void
SP_func_water(edict_t *self)
{
	vec3_t abs_movedir;

	if (!self)
	{
		return;
	}

	G_SetMovedir(self->s.angles, self->movedir);
	self->movetype = MOVETYPE_PUSH;
	self->solid = SOLID_BSP;
	gi.setmodel(self, self->model);

	/* calculate second position */
	VectorCopy(self->s.origin, self->pos1);
	VectorAbs(self->movedir, abs_movedir);
	self->moveinfo.distance = DotProduct(abs_movedir, self->size) - st.lip;
	VectorMA (self->pos1, self->moveinfo.distance, self->movedir, self->pos2);

	/* if it starts open, switch the positions */
	if (self->spawnflags & DOOR_START_OPEN)
	{
		VectorCopy(self->pos2, self->s.origin);
		VectorCopy(self->pos1, self->pos2);
		VectorCopy(self->s.origin, self->pos1);
	}

	VectorCopy(self->pos1, self->moveinfo.start_origin);
	VectorCopy(self->s.angles, self->moveinfo.start_angles);
	VectorCopy(self->pos2, self->moveinfo.end_origin);
	VectorCopy(self->s.angles, self->moveinfo.end_angles);

	VectorSubtract(self->maxs, self->mins, self->s.bmodel_origin);
	Vec3ScaleAssign(0.5, self->s.bmodel_origin);
	VectorAdd(self->mins, self->s.bmodel_origin, self->s.bmodel_origin);

	self->moveinfo.state = STATE_BOTTOM;

	if (!self->speed)
	{
		self->speed = 25;
	}

	self->moveinfo.accel = self->moveinfo.decel =
		self->moveinfo.speed = self->speed;

	if (!self->wait)
	{
		self->wait = -1;
	}

	self->moveinfo.wait = self->wait;

	self->use = door_use;

	if (self->wait == -1)
	{
		self->spawnflags |= DOOR_TOGGLE;
	}

	self->classname = "func_door";

	gi.linkentity(self);
}

static void
train_anim(edict_t *self)
{

	if ((self->s.frame == 0)  && (self->moveinfo.sound_middle))   // Start sound if there is one
		gi.sound(self, CHAN_VOICE, self->moveinfo.sound_middle, 1, ATTN_NORM, 0);

	if ((self->s.frame + 1)  < self->count)
	{
		++self->s.frame;
		self->nextthink = level.time + FRAMETIME;
		self->think = train_anim;
	}
	else
		train_next (self);
}

static void
train_animbackwards(edict_t *self)
{

	if (((self->s.frame + 1) == self->count) && (self->moveinfo.sound_middle))   // Start sound if there is one
		gi.sound(self, CHAN_VOICE, self->moveinfo.sound_middle, 1, ATTN_NORM, 0);

	if (self->s.frame > 0)
	{
		--self->s.frame;
		self->nextthink = level.time + FRAMETIME;
		self->think = train_animbackwards;
	}
	else
		train_next (self);
}

#define TRAIN_START_ON		1
#define TRAIN_TOGGLE		2
#define TRAIN_BLOCK_STOPS	4

/* ==================================================================== */

/*
 * QUAKED func_train (0 .5 .8) ? START_ON TOGGLE BLOCK_STOPS
 *
 * Trains are moving platforms that players can ride.
 * The targets origin specifies the min point of the train
 * at each corner. The train spawns at the first target it
 * is pointing at. If the train is the target of a button
 * or trigger, it will not begin moving until activated.

-------KEYS------
NO_CLIP - train will not block anything.

----------SPAWNFLAGS-----------
HASORIGIN - makes train move from an origin brush rather than the lower left point of the train.
-----KEYS-------

speed -	default 100
dmg	  -	default	2
noise -	looping file to play when the train is in motion
- objects/piston.wav for large steam pistons in ogle2 and cloudlabs
- objects/winch2.wav for wooden ore hauler going across river

rotate - speed train should rotate at
wait - -1 : stop and don't move again until triggered
       -3 : stop and explode
	   -4 : go through animations (only if a model)
file - specifies the train is a model.  This is the exact directory of the model.
count - number of frames in animation (only if a model)
example   models/objects/broom/tris.fm
materialtype -
	0 = GIB_WOOD
	1 = GIB_GREYSTONE (default)
	2 = GIB_CLOTH
	3 = GIB_METALLIC

	9 = GIB_BROWNSTONE
	10 = GIB_NONE - just makes smoke

*/
void
train_blocked(edict_t *self, edict_t *other)
{
	if (!self || !other)
	{
		return;
	}

	if ((other->svflags & SVF_MONSTER) && (!other->client) && !(other->svflags & SVF_BOSS))
	{
		// give it a chance to go away on it's own terms (like gibs)
		T_Damage (other, self, self, vec3_origin, other->s.origin, vec3_origin, 3000, 1, DAMAGE_AVOID_ARMOR,MOD_CRUSH);
		// if it's still there, nuke it
		if (other->health > 0)
			BecomeDebris(other);
		return;
	}

	if (level.time < self->touch_debounce_time)
	{
		return;
	}

	if (!self->dmg)
	{
		return;
	}

	self->touch_debounce_time = level.time + 0.5;
	T_Damage(other, self, self, vec3_origin, other->s.origin,
			vec3_origin, self->dmg, 1, 0, MOD_CRUSH);
}

/* ->moveinfo.endfunc = train_wait; */
void
train_wait(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->target_ent->moveinfo.sound_middle)
		gi.sound(self->target_ent, CHAN_VOICE, self->target_ent->moveinfo.sound_middle, 1, ATTN_NORM, 0);

	if (self->target_ent->pathtarget)
	{
		const char *savetarget;
		edict_t *ent;

		ent = self->target_ent;
		savetarget = ent->target;
		ent->target = ent->pathtarget;
		G_UseTargets(ent, self->activator);
		ent->target = savetarget;

		/* make sure we didn't get killed by a killtarget */
		if (!self->inuse)
		{
			return;
		}
	}

	if (self->moveinfo.wait)
	{
		if (self->moveinfo.wait > 0)
		{
			self->nextthink = level.time + self->moveinfo.wait;
			self->think = train_next;
		}
		else if (self->moveinfo.wait == -3)
		{
			BecomeDebris(self);
			return;
		}
		else if (self->moveinfo.wait == -4)	// Make model animate
		{
			if ((self->s.frame + 1)  < self->count)
			{
				train_anim(self);
			}
			else
			{
				train_animbackwards(self);
			}
		}
		else if (self->spawnflags & TRAIN_TOGGLE)  // && wait < 0
		{
			train_next(self);
			self->spawnflags &= ~TRAIN_START_ON;
			VectorClear(self->velocity);
			self->nextthink = 0;
		}

		if (!(self->flags & FL_TEAMSLAVE))
		{
			if (self->moveinfo.sound_end)
			{
				gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
						self->moveinfo.sound_end, 1,
						ATTN_STATIC, 0);
			}

			self->s.sound = 0;
		}
	}
	else
	{
		train_next(self);
	}
}

void
train_next(edict_t *self)
{
	edict_t *ent;
	vec3_t dest;
	qboolean first;

	if (!self)
	{
		return;
	}

	first = true;

again:

	if (!self->target)
	{
		return;
	}

	ent = G_PickTarget(self->target);

	if (!ent)
	{
		gi.dprintf("train_next: bad target %s\n", self->target);
		return;
	}

	self->target = ent->target;

	/* check for a teleport path_corner */
	if (ent->spawnflags & SPAWNFLAG_PATH_CORNER_TELEPORT)
	{
		if (!first)
		{
			gi.dprintf("connected teleport path_corners, see %s at %s\n",
					ent->classname, vtos(ent->s.origin));
			return;
		}

		first = false;

		VectorSubtract(ent->s.origin, self->mins, self->s.origin);
		VectorCopy(self->s.origin, self->s.old_origin);
		gi.linkentity(self);
		goto again;
	}

	self->moveinfo.wait = ent->wait;
	self->target_ent = ent;

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_start)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					self->moveinfo.sound_start, 1,
					ATTN_STATIC, 0);
		}

		self->s.sound = self->moveinfo.sound_middle;
		self->s.sound_data = (255 & ENT_VOL_MASK) | ATTN_IDLE;
	}


	if (self->spawnflags & 8)	// Has an origin
	{
		VectorCopy(ent->s.origin, dest);
	}
	else
	{
		// No origin
		VectorSubtract(ent->s.origin, self->mins, dest);
	}

	self->moveinfo.state = STATE_TOP;
	VectorCopy(self->s.origin, self->moveinfo.start_origin);
	VectorCopy(dest, self->moveinfo.end_origin);

	if (ent->speed)
	{
		self->moveinfo.speed = self->speed = ent->speed;
		self->moveinfo.accel = self->moveinfo.decel = self->moveinfo.speed;
	}

	Move_Calc(self, dest, train_wait);

	self->spawnflags |= TRAIN_START_ON;

	// Snap the train to the last ending angle
	VectorCopy(self->moveinfo.end_angles, self->s.angles);
	// Recalc new angles
	TrainAngleMove_Calc(self, ent, dest);
}

static void
train_resume(edict_t *self)
{
	edict_t *ent;
	vec3_t dest;

	if (!self)
	{
		return;
	}

	ent = self->target_ent;

	VectorSubtract(ent->s.origin, self->mins, dest);
	self->moveinfo.state = STATE_TOP;
	VectorCopy(self->s.origin, self->moveinfo.start_origin);
	VectorCopy(dest, self->moveinfo.end_origin);
	Move_Calc(self, dest, train_wait);
	self->spawnflags |= TRAIN_START_ON;
}

void
func_train_find(edict_t *self)
{
	edict_t *ent;

	if (!self)
	{
		return;
	}

	if (!self->target)
	{
		gi.dprintf("%s: no target provided\n", __func__);
		self->think = NULL;
		return;
	}

	ent = G_PickTarget(self->target);

	if (!ent)
	{
		gi.dprintf("%s: target '%s' not found\n", __func__, self->target);
		self->think = NULL;
		return;
	}

	self->target = ent->target;

	if (Vec3NotZero(self->s.origin))
	{
		VectorCopy(ent->s.origin, self->s.origin);
	}
	else
	{
		VectorSubtract(ent->s.origin, self->mins, self->s.origin);
	}

	gi.linkentity(self);

	/* if not triggered, start immediately */
	if (!self->targetname)
	{
		self->spawnflags |= TRAIN_START_ON;
	}

	if (self->spawnflags & TRAIN_START_ON)
	{
		self->nextthink = level.time + FRAMETIME;
		self->think = train_next;
		self->activator = self;
	}
	else
	{
		self->think = NULL;
	}
}

void
train_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	self->activator = activator;

	if (Vec3NotZero(self->velocity))
		return;

	if (self->spawnflags & TRAIN_START_ON)
	{
		if (!(self->spawnflags & TRAIN_TOGGLE))
		{
			return;
		}

		self->spawnflags &= ~TRAIN_START_ON;
		VectorClear(self->velocity);
		self->nextthink = 0;
	}
	else
	{
		if (self->target_ent)
		{
			train_resume(self);
		}
		else
		{
			train_next(self);
		}
	}
}

void
SP_func_train(edict_t *self)
{
	vec3_t space;
	float spacecube;

	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;

	self->blocked = train_blocked;

	if (self->spawnflags & TRAIN_BLOCK_STOPS)
	{
		self->dmg = 0;
	}
	else
	{
		if (!self->dmg)
		{
			self->dmg = 100;
		}
	}

	if (st.file)
	{
		if (self->spawnflags & 16)   // Non-blocking?
			self->solid = SOLID_NOT;
		else
			self->solid = SOLID_BBOX;
		self->s.modelindex = gi.modelindex(st.file);
		VectorCopy(self->s.angles,self->moveinfo.end_angles);
	}
	else
	{
		VectorClear (self->s.angles);
		if (self->spawnflags & 16)   // Non-blocking?
			self->solid = SOLID_NOT;
		else
			self->solid = SOLID_BSP;
		gi.setmodel(self, self->model);
	}

	if (st.noise)
	{
		self->moveinfo.sound_middle = gi.soundindex(st.noise);
	}

	if (!self->speed)
	{
		self->speed = 100;
	}

	if (!self->gib)
		self->gib = GIB_GREYSTONE;

	self->moveinfo.speed = self->speed;
	self->moveinfo.accel = self->moveinfo.decel = self->moveinfo.speed;

	self->use = train_use;

	VectorClear(self->movedir);

	if (st.rotate)
		VectorScale (self->movedir, st.rotate, self->avelocity);
	else
		VectorClear(self->avelocity);

	VectorSubtract(self->maxs, self->mins, space);
	spacecube = space[0] * space[1] * space[2];
	self->mass = spacecube / 64;   //

	VectorSubtract(self->maxs, self->mins, self->s.bmodel_origin);
	Vec3ScaleAssign(0.5, self->s.bmodel_origin);
	VectorAdd(self->mins, self->s.bmodel_origin, self->s.bmodel_origin);

	gi.linkentity(self);

	if (self->target)
	{
		/* start trains on the second frame, to make
		 * sure their targets have had a chance to spawn */
		self->nextthink = level.time + FRAMETIME;
		self->think = func_train_find;
	}
	else
	{
		gi.dprintf("%s without a target at %s\n", self->classname,
			vtos(self->absmin));
	}
}

/* ==================================================================== */

/*
 * QUAKED trigger_elevator (0.3 0.1 0.6) (-8 -8 -8) (8 8 8)
 */
void
trigger_elevator_use(edict_t *self, edict_t *other,
		edict_t *activator /* unused */)
{
	edict_t *target;
	edict_t *train;

	if (!self || !other)
	{
		return;
	}

	train = self->movetarget;

	if (!train || !train->inuse ||
		!train->classname || strcmp(train->classname, "func_train") != 0)
	{
		return;
	}

	if (train->nextthink)
	{
		return;
	}

	if (!other->pathtarget)
	{
		gi.dprintf("elevator used with no pathtarget\n");
		return;
	}

	target = G_PickTarget(other->pathtarget);

	if (!target)
	{
		gi.dprintf("elevator used with bad pathtarget: %s\n",
				other->pathtarget);
		return;
	}

	train->target_ent = target;
	train_resume(train);
}

void
trigger_elevator_init(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->target)
	{
		gi.dprintf("trigger_elevator has no target\n");
		return;
	}

	self->movetarget = G_PickTarget(self->target);

	if (!self->movetarget)
	{
		gi.dprintf("trigger_elevator unable to find target %s\n", self->target);
		return;
	}

	if (strcmp(self->movetarget->classname, "func_train") != 0)
	{
		gi.dprintf("trigger_elevator target %s is not a train\n", self->target);
		return;
	}

	self->use = trigger_elevator_use;
	self->svflags = SVF_NOCLIENT;
}

void
SP_trigger_elevator(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->classID = CID_TRIGGER;

	self->think = trigger_elevator_init;
	self->nextthink = level.time + FRAMETIME;
}

/* ==================================================================== */

/*
 * QUAKED func_timer (0.3 0.1 0.6) (-8 -8 -8) (8 8 8) START_ON
 *
 * "wait"	base time between triggering all targets, default is 1
 * "random"	wait variance, default is 0
 *
 * so, the basic time between firing is a random time
 * between (wait - random) and (wait + random)
 *
 * "delay"			delay before first firing when turned on, default is 0
 * "pausetime"		additional delay used only the very first time
 *                  and only if spawned with START_ON
 *
 * These can used but not touched.
 */
void
func_timer_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	G_UseTargets(self, self->activator);
	self->nextthink = level.time + self->wait + crandom() * self->random;
}

void
func_timer_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	self->activator = activator;

	/* if on, turn it off */
	if (self->nextthink)
	{
		self->nextthink = 0;
		return;
	}

	/* turn it on */
	if (self->delay)
	{
		self->nextthink = level.time + self->delay;
	}
	else
	{
		func_timer_think(self);
	}
}

void
SP_func_timer(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->wait)
	{
		self->wait = 1.0;
	}

	self->use = func_timer_use;
	self->think = func_timer_think;

	if (self->random >= self->wait)
	{
		self->random = self->wait - FRAMETIME;
		gi.dprintf("%s at %s has random >= wait\n",
				self->classname, vtos(self->s.origin));
	}

	if (self->spawnflags & SPAWNFLAG_TIMER_START_ON)
	{
		self->nextthink = level.time + 1.0 + st.pausetime + self->delay +
						  self->wait + crandom() * self->random;
		self->activator = self;
	}

	self->svflags = SVF_NOCLIENT;
}

/* ==================================================================== */

/*
 * QUAKED func_conveyor (0 .5 .8) ? START_ON TOGGLE
 *
 * Conveyors are stationary brushes that move what's on them.
 * The brush should be have a surface with at least one current
 * content enabled.
 *
 * speed	default 100
 */
void
func_conveyor_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_CONVEYOR_START_ON)
	{
		self->speed = 0;
		self->spawnflags &= ~SPAWNFLAG_CONVEYOR_START_ON;
	}
	else
	{
		self->speed = self->count;
		self->spawnflags |= SPAWNFLAG_CONVEYOR_START_ON;
	}

	if (!(self->spawnflags & SPAWNFLAG_CONVEYOR_TOGGLE))
	{
		self->count = 0;
	}
}

void
SP_func_conveyor(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->speed)
	{
		self->speed = 100;
	}

	if (!(self->spawnflags & SPAWNFLAG_CONVEYOR_START_ON))
	{
		self->count = self->speed;
		self->speed = 0;
	}

	self->use = func_conveyor_use;

	gi.setmodel(self, self->model);
	self->solid = SOLID_BSP;
	gi.linkentity(self);
}

/* ==================================================================== */

/*
 * QUAKED func_door_secret (0 .5 .8) ? always_shoot 1st_left 1st_down
 * A secret door. Slide back and then to the side.
 *
 * open_once	doors never closes
 * 1st_left		1st move is left of arrow
 * 1st_down		1st move is down from arrow
 * always_shoot	door is shootebale even if targeted
 *
 * "angle"		determines the direction
 * "dmg"		damage to inflic when blocked (default 2)
 * "wait"		how long to hold in the open position (default 5, -1 means hold)
"sounds"
0)	silent
1)	generic door
2)	heavy stone door
3)  for swing arm on palace level
4)  for stone bridge in palace level
5)  small/medium wood door swinging
6)  large/huge wood door swinging
7)  medium sized stone/wood door sliding
8)  large stone/wood sliding door or portcullis
9)  average metal door swinging
10) Fast sliding doors
11) Hive, Metal, Multipaneled sliding
12) Huge stone door swinging
13) Medium/large elevator
14) Crane (warehouse)
15) hammerlike pump in oglemine1
16) sliding metal table in cloudlabs
17) lab table which rotates up to ceiling - cloublabs
18) piston sound
19) short, sharp metal clang
20) something going under water
21) the bam sound
 */
void
door_secret_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /*unused */)
{
	if (!self)
	{
		return;
	}

	/* make sure we're not already moving */
	if (!VectorCompare(self->s.origin, vec3_origin))
	{
		return;
	}

	if (self->moveinfo.sound_start)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_start, 1, ATTN_IDLE, 0);
	}

	Move_Calc(self, self->pos1, door_secret_move1);
	door_use_areaportals(self, true);
}

/* ->moveinfo.endfunc = door_secret_move1; */
void
door_secret_move1(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->nextthink = level.time + 1.0;
	self->think = door_secret_move2;
}

void
door_secret_move2(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.sound_middle)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_middle, 1, ATTN_IDLE, 0);
	}

	Move_Calc(self, self->pos2, door_secret_move3);
}

/* ->moveinfo.endfunc = door_secret_move3; */
void
door_secret_move3(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.sound_end)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_end, 1, ATTN_IDLE, 0);
	}

	if (self->wait == -1)
	{
		return;
	}

	self->nextthink = level.time + self->wait;
	self->think = door_secret_move4;
}

void
door_secret_move4(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.sound_middle)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_middle, 1, ATTN_IDLE, 0);
	}

	Move_Calc(self, self->pos1, door_secret_move5);
}

/* ->moveinfo.endfunc = door_secret_move5; */
void
door_secret_move5(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.sound_end)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_end, 1, ATTN_IDLE, 0);
	}

	self->nextthink = level.time + 1.0;
	self->think = door_secret_move6;
}

void
door_secret_move6(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->moveinfo.sound_start)
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE, self->moveinfo.sound_start, 1, ATTN_IDLE, 0);
	}

	Move_Calc(self, vec3_origin, door_secret_done);
}

/* ->moveinfo.endfunc = door_secret_done; */
void
door_secret_done(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(self->targetname) || (self->spawnflags & SECRET_ALWAYS_SHOOT))
	{
		self->health = 0;
		self->takedamage = DAMAGE_YES;
	}

	door_use_areaportals(self, false);
}

void
door_secret_blocked(edict_t *self, edict_t *other)
{
	if (!self || !other)
	{
		return;
	}

	if ((other->svflags & SVF_MONSTER) && (!other->client) && !(other->svflags & SVF_BOSS))
	{
		/* give it a chance to go away on it's own terms (like gibs) */
		T_Damage(other, self, self, vec3_origin, other->s.origin,
				vec3_origin, 3000, 1, DAMAGE_AVOID_ARMOR,MOD_CRUSH);
		/* if it's still there, nuke it */
		if (other->health > 0)
			BecomeDebris(other);
		return;
	}

	if (level.time < self->touch_debounce_time)
	{
		return;
	}

	self->touch_debounce_time = level.time + 0.5;

	T_Damage(other, self, self, vec3_origin, other->s.origin,
			vec3_origin, self->dmg, 1, 0, MOD_CRUSH);
}

void
door_secret_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
		int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self || !attacker)
	{
		return;
	}

	self->takedamage = DAMAGE_NO;
	door_secret_use(self, attacker, attacker);
}

void
SP_func_door_secret(edict_t *ent)
{
	vec3_t forward, right, up;
	float side;
	float width;
	float length;

	if (!ent)
	{
		return;
	}

	door_sounds(ent);

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_BSP;
	gi.setmodel(ent, ent->model);

	ent->blocked = door_secret_blocked;
	ent->use = door_secret_use;

	if (!(ent->targetname) || (ent->spawnflags & SECRET_ALWAYS_SHOOT))
	{
		ent->health = 0;
		ent->takedamage = DAMAGE_YES;
		ent->die = door_secret_die;
	}

	if (!ent->dmg)
	{
		ent->dmg = 2;
	}

	if (!ent->wait)
	{
		ent->wait = 5;
	}

	ent->moveinfo.accel = ent->moveinfo.decel =
			ent->moveinfo.speed = 50;

	/* calculate positions */
	AngleVectors(ent->s.angles, forward, right, up);
	VectorClear(ent->s.angles);
	side = 1.0 - (ent->spawnflags & SECRET_1ST_LEFT);

	if (ent->spawnflags & SECRET_1ST_DOWN)
	{
		width = fabs(DotProduct(up, ent->size));
	}
	else
	{
		width = fabs(DotProduct(right, ent->size));
	}

	length = fabs(DotProduct(forward, ent->size));

	if (ent->spawnflags & SECRET_1ST_DOWN)
	{
		VectorMA(ent->s.origin, -1 * width, up, ent->pos1);
	}
	else
	{
		VectorMA(ent->s.origin, side * width, right, ent->pos1);
	}

	if (st.lip)
	{
		length = length - st.lip;
	}

	VectorMA(ent->pos1, length, forward, ent->pos2);

	if (ent->health)
	{
		ent->takedamage = DAMAGE_YES;
		ent->die = door_killed;
		ent->max_health = ent->health;
	}
	else if (ent->targetname && ent->message)
	{
		gi.soundindex("misc/talk.wav");
		ent->touch = door_touch;
	}

	ent->classname = "func_door";

	gi.linkentity(ent);
}

/* ==================================================================== */

/*
 * QUAKED func_killbox (1 0 0) ?
 *
 * Kills everything inside when fired,
 * irrespective of protection.
 */
void
use_killbox(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	KillBox(self);
}

void
SP_func_killbox(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, ent->model);
	ent->use = use_killbox;
	ent->svflags = SVF_NOCLIENT;
}

/*
 * QUAKED rotating_light (0 .5 .8) (-8 -8 -8) (8 8 8) START_OFF ALARM
 * "health"	if set, the light may be killed.
 */

#define SPAWNFLAG_ROTATING_LIGHT_START_OFF 1
#define SPAWNFLAG_ROTATING_LIGHT_ALARM 2
#define START_OFF SPAWNFLAG_ROTATING_LIGHT_START_OFF

void
rotating_light_alarm(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_ROTATING_LIGHT_START_OFF)
	{
		self->think = NULL;
		self->nextthink = 0;
	}
	else
	{
		gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
				self->moveinfo.sound_start, 1,
				ATTN_STATIC, 0);
		self->nextthink = level.time + 1;
	}
}

void
rotating_light_killed(edict_t *self, edict_t *inflictor /* unused */,
		edict_t *attacker /* unused */, int damage /* unused */,
		const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_WELDING_SPARKS);
	gi.WriteByte(30);
	gi.WritePosition(self->s.origin);
	gi.WriteDir(vec3_origin);
	gi.WriteByte(0xe0 + (randk() & 7));
	gi.multicast(self->s.origin, MULTICAST_PVS);

	self->s.effects &= ~EF_SPINNINGLIGHTS;
	self->use = NULL;

	self->think = G_FreeEdict;
	self->nextthink = level.time + 0.1;
}

void
rotating_light_use(edict_t *self, edict_t *other /* unused */,
		edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_ROTATING_LIGHT_START_OFF)
	{
		self->spawnflags &= ~SPAWNFLAG_ROTATING_LIGHT_START_OFF;
		self->s.effects |= EF_SPINNINGLIGHTS;

		if (self->spawnflags & SPAWNFLAG_ROTATING_LIGHT_ALARM)
		{
			self->think = rotating_light_alarm;
			self->nextthink = level.time + 0.1;
		}
	}
	else
	{
		self->spawnflags |= SPAWNFLAG_ROTATING_LIGHT_START_OFF;
		self->s.effects &= ~EF_SPINNINGLIGHTS;
	}
}

void
SP_rotating_light(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_STOP;
	self->solid = SOLID_BBOX;

	self->s.modelindex = gi.modelindex("models/objects/light/tris.md2");

	self->s.frame = 0;

	self->use = rotating_light_use;

	if (self->spawnflags & SPAWNFLAG_ROTATING_LIGHT_START_OFF)
	{
		self->s.effects &= ~EF_SPINNINGLIGHTS;
	}
	else
	{
		self->s.effects |= EF_SPINNINGLIGHTS;
	}

	if (!self->speed)
	{
		self->speed = 32;
	}

	if (!self->health)
	{
		self->health = 10;
		self->max_health = self->health;
		self->die = rotating_light_killed;
		self->takedamage = DAMAGE_YES;
	}
	else
	{
		self->max_health = self->health;
		self->die = rotating_light_killed;
		self->takedamage = DAMAGE_YES;
	}

	if (self->spawnflags & SPAWNFLAG_ROTATING_LIGHT_ALARM)
	{
		self->moveinfo.sound_start = gi.soundindex("misc/alarm.wav");
	}

	gi.linkentity(self);
}

/*
 * QUAKED func_object_repair (1 .5 0) (-8 -8 -8) (8 8 8)
 * object to be repaired.
 * The default delay is 1 second
 * "delay" the delay in seconds for spark to occur
 */
void
object_repair_fx(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->nextthink = level.time + ent->delay;

	if (ent->health <= 100)
	{
		ent->health++;
	}
	else
	{
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_WELDING_SPARKS);
		gi.WriteByte(10);
		gi.WritePosition(ent->s.origin);
		gi.WriteDir(vec3_origin);
		gi.WriteByte(0xe0 + (randk() & 7));
		gi.multicast(ent->s.origin, MULTICAST_PVS);
	}
}

void
object_repair_dead(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	G_UseTargets(ent, ent);
	ent->nextthink = level.time + 0.1;
	ent->think = object_repair_fx;
}

void
object_repair_sparks(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->health < 0)
	{
		ent->nextthink = level.time + 0.1;
		ent->think = object_repair_dead;
		return;
	}

	ent->nextthink = level.time + ent->delay;

	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_WELDING_SPARKS);
	gi.WriteByte(10);
	gi.WritePosition(ent->s.origin);
	gi.WriteDir(vec3_origin);
	gi.WriteByte(0xe0 + (randk() & 7));
	gi.multicast(ent->s.origin, MULTICAST_PVS);
}

void
SP_object_repair(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->classname = "object_repair";
	ent->think = object_repair_sparks;
	ent->nextthink = level.time + 1.0;
	ent->health = 100;

	if (!ent->delay)
	{
		ent->delay = 1.0;
	}

	gi.linkentity(ent);
}

static void monsterspawner_go(edict_t *self)
{
	edict_t	*monster;
	vec3_t angle,holdorigin;
	vec3_t forward;
	trace_t trace;
	edict_t	*victim = NULL;
	buoy_t	*start_buoy, *end_buoy;
	int		end_buoy_index;
	int		num_attempts = 0;
	byte	o_mintel;
	vec3_t	buoydist;

	if (self->count<=0)
	{
		self->think = NULL;
		return;
	}

	VectorCopy(self->s.origin,holdorigin);
	holdorigin[2] -= 8;

	trace = gi.trace(self->s.origin,self->mins, self->maxs, holdorigin, self, MASK_MONSTERSOLID);
	if (trace.fraction != 1)
		return;

	monster = G_Spawn();
	monster->classname = ED_NewString(MonsterSpawnerClassname[self->style].name, true, TAG_LEVEL);

	/* copy my designer-modified fields to the monster to overrride defaults */
	monster->classID = CIDForSpawnerStyle[self->style];
	if (self->mintel)
		monster->mintel = self->mintel;
	else
		monster->mintel = MaxBuoysForClass[monster->classID];
	monster->melee_range = self->melee_range;
	monster->missile_range = self->missile_range;
	monster->min_missile_range = self->min_missile_range;
	monster->bypass_missile_chance = self->bypass_missile_chance;
	monster->jump_chance = self->jump_chance;
	monster->wakeup_distance = self->wakeup_distance;

	VectorCopy(self->rrs.scale, monster->rrs.scale);

	VectorScale(STDMinsForClass[monster->classID], AVG_VEC3T(monster->rrs.scale), monster->mins);
	VectorScale(STDMaxsForClass[monster->classID], AVG_VEC3T(monster->rrs.scale), monster->maxs);

	if (self->attenuation)
	{
		VectorClear(angle);
		angle[0] = flrand(0,360);
		AngleVectors(angle, forward, NULL, NULL);
		VectorMA(self->s.origin, self->attenuation, forward, monster->s.origin);
	}
	else if (self->spawnflags & 2)//randombuoy
	{
		//STEP 0: who are we after?
		if (self->enemy)
		{
			if (self->enemy->client)
			{
				victim = self->enemy;
			}
		}

		if (!victim)
			victim = level.sight_client;

		if (!victim)//no players
		{
			G_FreeEdict(monster);
			return;
		}

pickbuoy:
		num_attempts++;//avoid infinite loops
		if (num_attempts>100)
		{
			G_FreeEdict(monster);
			return;//can't find any buoys close enough
		}

		//step1: pick a random buoy
		start_buoy = &level.buoy_list[irand(0, level.active_buoys - 1)];

		//step2: make sure the buoy is within a certain range of the player (500)

		VectorSubtract(start_buoy->origin, victim->s.origin, buoydist);

		if (VectorLengthSquared(buoydist) >  250000)//more than 500 away
			goto pickbuoy;

		//step3: make sure the buoy is not visible to the player (unless assassin)
		if (monster->classID != CID_ASSASSIN)
		{
			if (visible_pos(victim, start_buoy->origin))
				goto pickbuoy;
		}
		//step4: if the player_buoy is defined, pick it, if not, find player's buoy
		if (level.player_buoy[victim->s.number] > NULL_BUOY)//could use player_last_buoy, but may not be reliable, and don't want to spend the time checking
			end_buoy = &level.buoy_list[level.player_buoy[victim->s.number]];
		else
		{
			end_buoy_index = MG_SetFirstBuoy(victim);
			if (end_buoy_index == NULL_BUOY)
			{
				G_FreeEdict(monster);
				return;//can't find a buoy for player
			}

			end_buoy = &level.buoy_list[end_buoy_index];
		}

		//step5: make sure the buoy is within 1/2 the mintel (no more than 10) buoys of the player's buoy
		monster->lastbuoy = NULL_BUOY;

		if (monster->mintel > 7)
			o_mintel = 7;
		else if (monster->mintel < 3)
			o_mintel = 3;
		else
			o_mintel = monster->mintel;

		monster->mintel = ceil(monster->mintel * 0.5);
		if (!find_next_buoy(monster, start_buoy->id, end_buoy->id))
		{
			monster->mintel = o_mintel;
			goto pickbuoy;//can't make connection within 1/2 mintel steps
		}
		monster->mintel = o_mintel;

		//step6: make sure nothing blocking is standing there
		monster->clipmask = MASK_MONSTERSOLID;
		if (!MG_MonsterAttemptTeleport(monster, start_buoy->origin, true))//ignorLOS since we checked above and can't see smonster at this point yet
			goto pickbuoy;//can't teleport there, there's something obstructing that spot- try another

		if (showbuoys->value)
			gi.dprintf("%s monsterspawn-teleported to buoy %s\n", monster->classname, start_buoy->targetname);
		//step7: ok, put them there, let's continue
	}
	else
		VectorCopy(self->s.origin, monster->s.origin);

	VectorCopy(self->s.angles, monster->s.angles);
	ED_CallSpawn(monster);

	--self->count;
	if (self->count > 0)
		monster->owner = self;

	if (self->enemy && !(self->spawnflags & 1))
	{//was activated
		if (self->enemy->client)
		{//monster_start_go will check their enemy and do a FoundTarget
			monster->enemy = self->enemy;
		}
		self->enemy = NULL;
	}

	if ((self->count > 0) && !(self->spawnflags & 1))//this ! was inside quotes, ! is before & in order of operations
	{
		self->think = monsterspawner_go;
		self->nextthink = level.time + self->wait;
	}
	else
	{
		self->think = NULL;
	}
}

static void monsterspawner_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->enemy = activator;
	monsterspawner_go(self);
}

/*
 * QUAKED func_monsterspawner (0 .5 .8) (-8 -8 -8) (8 8 8) ONDEATH RANDOMBUOY PEACEFUL
Triggerable monster spawner
-----SPAWNFLAGS--------------
ONDEATH - the next monster will not spawn until the current one is dead
RANDOMBUOY - the monster will be teleported to a random buoy that the player cannot see
PEACEFUL - Monsters are NOT spawned agry at ent that triggered spawner (monstrers will spawn angry only if the spawner was triggered by a player)
-----------KEYS--------------
count - number of monsters to spawn before stopping (default 1)
distance - radius which monster can spawn from monsterspawner
style - type of monster to spawn
 0 - nothing will spawn
 1 - RAT,
 2 - PLAGUEELF,
 3 - SPREADER,
 4 - GORGON,
 5 - CHKROKTK,
 6 - TCHEKRIK_MALE,
 7 - TCHEKRIK_FEMALE,
 8 - TCHEKRIK_MOTHERS,
 9 - HIGH_PRIESTESS,
10 - OGLE,
11 - SERAPH_OVERLORD,
12 - SERAPH_GUARD,
13 - ASSASSIN,
14 - MORCALAVIN,
15 - DRANOR,
16 - SIDHE_GUARD,
17 - SIERNAN,
18 - SSITHRA_SCOUT,
19 - SSITHRA_VICTIM,
20 - Mutant Ssithra
21 - Harpy
22 - Fish
23 - Chicken
24 - Plague Ssithra
25 - Gkrokon
26 - Giant Rat
27 - Palace Plague Guard
28 - Invisible Palace Plague Guard



wait - time to wait between spawnings (default 10)


The following fields can be applied to the func_monsterspawner so that the monsters spawned from it will have the values you give them.  The defaults are the monster's normal defaults.  Monsters who do not use buoys may not use all of these fields (ie: rats, harpies, fish, imps, etc.)

mintel - monster intelligence- this basically tells a monster how many buoys away an enemy has to be for it to give up.

melee_range - How close the player has to be, maximum, for the monster to go into melee.  If this is zero, the monster will never melee.  If it is negative, the monster will try to keep this distance from the player.  If the monster has a backup, he'll use it if too clode, otherwise, a negative value here means the monster will just stop running at the player at this distance.
	Examples:
		melee_range = 60 - monster will start swinging it player is closer than 60
		melee_range = 0 - monster will never do a mele attack
		melee_range = -100 - monster will never do a melee attack and will back away (if it has that ability) when player gets too close

missile_range - Maximum distance the player can be from the monster to be allowed to use it's ranged attack.

min_missile_range - Minimum distance the player can be from the monster to be allowed to use it's ranged attack.

bypass_missile_chance - Chance that a monster will NOT fire it's ranged attack, even when it has a clear shot.  This, in effect, will make the monster come in more often than hang back and fire.  A percentage (0 = always fire/never close in, 100 = never fire/always close in).- must be whole number

jump_chance - every time the monster has the opportunity to jump, what is the chance (out of 100) that he will... (100 = jump every time)- must be whole number

wakeup_distance - How far (max) the player can be away from the monster before it wakes up.  This just means that if the monster can see the player, at what distance should the monster actually notice him and go for him.
*/
void SP_func_monsterspawner (edict_t *self)
{

	self->solid = SOLID_NOT;

	if (self->style == MS_NOTHING)
	{
		gi.dprintf ("func_monsterspawner with a style of 0 at %s\n", vtos(self->s.origin));
	}
	else if (self->style >= MS_MAX)
	{
		gi.dprintf ("func_monsterspawner with a bad style of %d at %s\n",
			self->style, vtos(self->s.origin));
	}

	if (!self->count)
		self->count = 1;

	if (!self->wait)
		self->wait = 10;

	if (!self->rrs.scale[0] ||
		!self->rrs.scale[1] ||
		!self->rrs.scale[2])
	{
		VectorSet(self->rrs.scale, 1.0, 1.0, 1.0);
	}

	if (self->targetname)
		self->use = monsterspawner_use;
	else
	{
		self->think = monsterspawner_go;
		self->nextthink = level.time + self->wait;
	}

	self->attenuation = st.distance;

	self->enemy = NULL;

	gi.linkentity(self);

}

//===========================
//  These are just temp entities until the actual code is written for each monster
//===========================

/*
 * QUAKED monster_chkroktk (1 .5 0) (-16 -16 -26) (16 16 26) AMBUSH ASLEEP
 * The  chkroktk
 */
void SP_monster_chkroktk(edict_t *self)
{
	self->style = MS_CHKROKTK;
	monsterspawner_go(self);
}

/*
 * QUAKED character_sidhe_guard (1 .5 0) (-16 -16 -26) (16 16 26) AMBUSH ASLEEP
The Sidhe Guard
*/
void
SP_character_sidhe_guard(edict_t *self)
{
	self->style = MS_SIDHE_GUARD;
	monsterspawner_go(self);
}

/* ==================================================================== */

#define SPAWNFLAG_ROTATE_TRAIN_TOGGLE 2
#define SPAWNFLAG_ROTATE_TRAIN_BLOCK_STOPS 4

void rotate_train_next(edict_t *self);

void
RotateTrain_MoveDone(edict_t *self)
{
	VectorClear(self->velocity);
	VectorClear(self->avelocity);

	self->s.angles[0] = (int)self->s.angles[0] % 360;
	self->s.angles[1] = (int)self->s.angles[1] % 360;
	self->s.angles[2] = (int)self->s.angles[2] % 360;

	self->moveinfo.endfunc(self);
}

void
RotateTrain_MoveFinal(edict_t *self)
{
	if (self->moveinfo.remaining_distance == 0)
	{
		RotateTrain_MoveDone(self);
		return;
	}

	VectorScale(self->moveinfo.dir, self->moveinfo.remaining_distance * 10.0f,
		    self->velocity);

	if (!VectorCompare(self->rotate, vec3_origin))
	{
		vec3_t delta;

		VectorSubtract(self->moveinfo.end_angles, self->s.angles, delta);
		if (VectorCompare(delta, vec3_origin))
		{
			VectorClear(self->avelocity);
		}
		else
		{
			VectorScale(delta, 10.0f, self->avelocity);
		}
	}

	self->think = RotateTrain_MoveDone;
	self->nextthink = level.time + FRAMETIME;
}

void
RotateTrain_MoveBegin(edict_t *self)
{
	float frames, travel_time;

	if ((self->moveinfo.speed * FRAMETIME) >= self->moveinfo.remaining_distance)
	{
		RotateTrain_MoveFinal(self);
		return;
	}

	VectorScale(self->moveinfo.dir, self->moveinfo.speed, self->velocity);

	travel_time = self->moveinfo.remaining_distance / self->moveinfo.speed;
	frames = (float)floor(travel_time * 10.0f);
	self->moveinfo.remaining_distance -=
		frames * self->moveinfo.speed * FRAMETIME;

	if (!VectorCompare(self->rotate, vec3_origin))
	{
		vec3_t delta;

		VectorSubtract(self->moveinfo.end_angles,
			self->moveinfo.start_angles, delta);

		if (VectorCompare(delta, vec3_origin))
		{
			VectorClear(self->avelocity);
		}
		else
		{
			if (self->duration > 0)
			{
				travel_time = self->duration;
			}
			else
			{
				travel_time = VectorLength(delta) / self->moveinfo.speed;
			}

			frames = (float)floor(travel_time * 10.0f);
			VectorScale(delta, 1.0f / travel_time, self->avelocity);
		}
	}

	self->think = RotateTrain_MoveFinal;
	self->nextthink = level.time + frames * FRAMETIME;
}

void
rotate_train_wait(edict_t *self)
{
	if (self->target_ent->pathtarget)
	{
		const char *savetarget;
		edict_t *ent;

		ent = self->target_ent;
		savetarget = ent->target;
		ent->target = ent->pathtarget;
		G_UseTargets(ent, self->activator);
		ent->target = savetarget;

		if (!self->inuse)
		{
			return;
		}
	}

	if (self->moveinfo.wait)
	{
		if (self->moveinfo.wait > 0)
		{
			self->nextthink = level.time + self->moveinfo.wait;
			self->think = rotate_train_next;
		}
		else if (self->spawnflags & SPAWNFLAG_ROTATE_TRAIN_TOGGLE)
		{
			rotate_train_next(self);
			self->spawnflags &= ~SPAWNFLAG_TRAIN_START_ON;
			VectorClear(self->velocity);
			self->nextthink = 0;
		}

		if (!(self->flags & FL_TEAMSLAVE))
		{
			if (self->moveinfo.sound_end)
			{
				gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
					 self->moveinfo.sound_end, 1, ATTN_STATIC, 0);
			}
			self->s.sound = 0;
		}
	}
	else
	{
		rotate_train_next(self);
	}
}

static void
RotateTrain_MoveCalc(edict_t *self, vec3_t dest)
{
	VectorClear(self->velocity);
	VectorSubtract(dest, self->s.origin, self->moveinfo.dir);
	self->moveinfo.remaining_distance = VectorNormalize(self->moveinfo.dir);
	self->moveinfo.endfunc = rotate_train_wait;

	if (self->duration > 0)
	{
		self->moveinfo.speed =
			self->moveinfo.remaining_distance / self->duration;
	}
	else
	{
		self->moveinfo.speed = self->speed;
	}

	if (!VectorCompare(self->rotate, vec3_origin))
	{
		VectorCopy(self->s.angles, self->moveinfo.start_angles);
		VectorCopy(self->s.angles, self->moveinfo.end_angles);
		VectorAdd(self->moveinfo.end_angles, self->rotate,
			  self->moveinfo.end_angles);
	}
	else if (!VectorCompare(self->speeds, vec3_origin))
	{
		VectorCopy(self->speeds, self->avelocity);
	}

	if (level.current_entity ==
	    ((self->flags & FL_TEAMSLAVE) ? self->teammaster : self))
	{
		RotateTrain_MoveBegin(self);
	}
	else
	{
		self->think = RotateTrain_MoveBegin;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
rotate_train_next(edict_t *self)
{
	qboolean first;
	edict_t *ent;

	first = true;

again:
	if (!self->target)
	{
		return;
	}

	ent = G_PickTarget(self->target);
	if (!ent)
	{
		gi.dprintf("train_next: bad target %s\n", self->target);
		return;
	}

	self->target = ent->target;

	if (ent->spawnflags & SPAWNFLAG_PATH_CORNER_TELEPORT)
	{
		if (!first)
		{
			gi.dprintf("connected teleport path_corners, see %s at %s\n",
				   ent->classname, vtos(ent->s.origin));
			return;
		}

		first = false;
		VectorCopy(ent->s.origin, self->s.origin);
		VectorCopy(self->s.origin, self->s.old_origin);
		self->s.event = EV_OTHER_TELEPORT;
		gi.linkentity(self);
		goto again;
	}

	self->moveinfo.wait = ent->wait;
	self->target_ent = ent;

	if (!(self->flags & FL_TEAMSLAVE))
	{
		if (self->moveinfo.sound_start)
		{
			gi.sound(self, CHAN_NO_PHS_ADD + CHAN_VOICE,
				 self->moveinfo.sound_start, 1, ATTN_STATIC, 0);
		}
		self->s.sound = self->moveinfo.sound_middle;
	}

	if (ent->duration > 0)
	{
		self->duration = ent->duration;
	}
	else
	{
		self->duration = 0;
	}

	if (ent->speed > 0)
	{
		self->speed = ent->speed;
	}

	if (!VectorCompare(ent->rotate, vec3_origin))
	{
		VectorCopy(ent->rotate, self->rotate);
	}
	else
	{
		VectorClear(self->rotate);
	}

	if (!VectorCompare(ent->speeds, vec3_origin))
	{
		VectorCopy(ent->speeds, self->speeds);
	}
	else
	{
		VectorClear(self->speeds);
	}

	VectorCopy(self->s.origin, self->moveinfo.start_origin);
	VectorCopy(ent->s.origin, self->moveinfo.end_origin);

	RotateTrain_MoveCalc(self, ent->s.origin);
	self->spawnflags |= SPAWNFLAG_TRAIN_START_ON;
}

static void
rotate_train_resume(edict_t *self)
{
	if (!self || !self->target_ent)
	{
		return;
	}

	VectorCopy(self->s.origin, self->moveinfo.start_origin);
	VectorCopy(self->target_ent->s.origin, self->moveinfo.end_origin);

	RotateTrain_MoveCalc(self, self->target_ent->s.origin);
	self->spawnflags |= SPAWNFLAG_TRAIN_START_ON;
}

void
rotate_train_find(edict_t *self)
{
	edict_t *ent;

	if (!self->target)
	{
		gi.dprintf("train_find: no target\n");
		return;
	}

	ent = G_PickTarget(self->target);
	if (!ent)
	{
		gi.dprintf("train_find: target %s not found\n", self->target);
		return;
	}

	self->target = ent->target;

	if (ent->duration > 0)
	{
		self->duration = ent->duration;
	}
	else
	{
		self->duration = 0;
	}

	if (!VectorCompare(ent->rotate, vec3_origin))
	{
		VectorCopy(ent->rotate, self->rotate);
	}
	else
	{
		VectorClear(self->rotate);
	}

	if (!VectorCompare(ent->speeds, vec3_origin))
	{
		VectorCopy(ent->speeds, self->speeds);
	}
	else
	{
		VectorClear(self->speeds);
	}

	VectorCopy(ent->s.origin, self->s.origin);
	gi.linkentity(self);

	if (!self->targetname)
	{
		self->spawnflags |= SPAWNFLAG_TRAIN_START_ON;
	}

	if (self->spawnflags & SPAWNFLAG_TRAIN_START_ON)
	{
		self->think = rotate_train_next;
		self->nextthink = level.time + FRAMETIME;
		self->activator = self;
	}
}

void
rotate_train_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->activator = activator;

	if (self->spawnflags & SPAWNFLAG_TRAIN_START_ON)
	{
		if (!(self->spawnflags & SPAWNFLAG_ROTATE_TRAIN_TOGGLE))
		{
			return;
		}

		self->spawnflags &= ~SPAWNFLAG_TRAIN_START_ON;
		VectorClear(self->velocity);
		self->nextthink = 0;
		return;
	}

	if (self->target_ent)
	{
		rotate_train_resume(self);
	}
	else
	{
		rotate_train_next(self);
	}
}

/*
 * QUAKED func_rotate_train (0 .5 .8) ? START_ON TOGGLE BLOCK_STOPS
 *
 * Oblivion: Rotating trains are moving platforms that players can ride.
 * The target origin specifies the exact point of the train at each corner.
 * The train spawns at the first target it is pointing at.
 * If the train is the target of a button or trigger, it will not begin moving
 * until activated.

 * "speed"		default 100
 * "dmg"		default 100
 * "noise"		looping sound to play when the train is in motion

 * Per-corner keys on path_corner:
 * "wait"		pause before advancing
 * "duration"	overrides travel time for the next leg
 * "rotate"	x y z angle delta for the next leg
 * "speeds"	x y z angular speeds for the next leg
 */
void
SP_func_rotate_train(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	VectorClear(self->s.angles);
	self->blocked = train_blocked;

	if (self->spawnflags & SPAWNFLAG_ROTATE_TRAIN_BLOCK_STOPS)
	{
		self->dmg = 0;
	}
	else if (!self->dmg)
	{
		self->dmg = 100;
	}

	self->solid = SOLID_BSP;
	gi.setmodel(self, self->model);

	if (st.noise)
	{
		self->moveinfo.sound_middle = gi.soundindex(st.noise);
	}

	if (!self->speed)
	{
		self->speed = 100;
	}

	if (self->duration <= 0)
	{
		self->duration = 0;
	}

	self->moveinfo.speed = self->speed;
	self->use = rotate_train_use;

	gi.linkentity(self);

	if (self->target)
	{
		self->think = rotate_train_find;
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		gi.dprintf("func_train without a target at %s\n", vtos(self->absmin));
	}
}
