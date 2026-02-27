#include "coach.h"
#include "core/constants.h"
#include "entities/ball.h"
#include "entities/team.h"
#include "game/scene.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <stdbool.h>

// Set to false to let the other team use their own logic (if you implement it)
// Set to true to test your logic on both teams
bool coach_both_teams = true;

/* -------------------------------------------------------------------------
 * Logic Functions
 *  TODO 1: You must implement the following functions in Phase 2.
 *        Each player in each team has its own functions.
 *        You can add new functions, but are NOT ALLOWED to remove
 *        the existing functions or change their structure.
 * ------------------------------------------------------------------------- 
 * ⚠️ STUDENT RULES FOR PHASE 2:
 * You are restricted to modifying ONLY specific variables in each function:
 *
 * 1. MOVEMENT FUNCTIONS (movement_logic_X_Y):
 * Allowed: player->velocity
 * Goal:    Determine the direction and speed of movement.
 *
 * 2. SHOOTING FUNCTIONS (shooting_logic_X_Y):
 * Allowed: ball->velocity
 * Goal:    Determine the direction and power of the kick/pass.
 *
 * 3. CHANGE STATE FUNCTIONS (change_state_logic_X_Y):
 * Allowed: player->state
 * Goal:    Switch between IDLE, MOVING, SHOOTING, or INTERCEPTING.
 *
 * NOTE: Directly modifying any other attributes will be flagged as a violation.
 * Thank you for your attention to this matter!
 * ------------------------------------------------------------------------- */

/* Utilities */
bool is_out_of_pitch(struct Vec2 position);
bool opponent_half(Scene *scene, int team);
void verify_velocity(Player *player);
struct Vec2 normalize(struct Vec2 a);

/* Roles movement logic */
static void striker_movement(struct Player *self, Scene *scene);
static void defender_movement(struct Player *self, Scene *scene);
static void goalkeeper_movement(struct Player *self, Scene *scene);

/* Roles state logic */
static void striker_change_state(struct Player *self, Scene *scene);
static void defender_change_state(struct Player *self, Scene *scene);
static void goalkeeper_change_state(struct Player *self, Scene *scene);

/* Utilities */
bool is_out_of_pitch(struct Vec2 position) {
    return position.x < PITCH_X || position.x > PITCH_X + PITCH_W ||
           position.y < PITCH_Y || position.y > PITCH_Y + PITCH_H;
}

bool opponent_half(Scene *scene, int team) {
struct Ball *ball = scene->ball;
    if (team == 1) {
        if (ball->position.x >= CENTER_X)
            return true;
        else
            return false;
    }
    else if (team == 2) {
        if (ball->position.x < CENTER_X)
            return true;
        else 
            return false;
    }
}

void verify_velocity(Player *player) {
    float limit = (player->talents.agility / MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY;

    if (fabs(player->velocity.x) > limit) {
        player->velocity.x = (player->velocity.x > 0 ? limit : -limit);
    }
    if (fabs(player->velocity.y) > limit) {
        player->velocity.y = (player->velocity.y > 0 ? limit : -limit);
    } 
}

struct Vec2 normalize(struct Vec2 a) {
    struct Vec2 res;
    res.x = a.x / lengthVec2(&a);
    res.y = a.y / lengthVec2(&a);
    return res;
}

/* Roles movement logic */
static void striker_movement(struct Player *self, Scene *scene) {

    int direction = (self->team == 1 ? 1 : -1);
    Vec2 player_base = get_positions(self->team, self->kit);
    player_base.x = player_base.x + direction * 200.0f;
    Vec2 target = player_base;
    
    float vertical_offset = get_positions(self->team, self->kit).y - CENTER_Y;
    float forward_offset = 200.0f;
    float backward_offset = 200.0f;

    float chase_distance = 400.0f;
    float press_distance = 200.0f;
    
    struct Ball *ball = scene->ball;
    
    if (ball->possessor == NULL) {
        float d = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
        if (d < chase_distance)
            target = ball->position;
        else
            target = player_base;
    }

    else if (ball->possessor->team == self->team) {
        target.x = ball->position.x + direction * forward_offset;
        target.y = ball->position.y + vertical_offset;
    }

    else {
        if (opponent_half(scene, self->team))
            target = player_base;
        else {
            target.x = ball->position.x - direction * press_distance;
            target.y = ball->position.y + vertical_offset;
        }
    }

    if (self->team == 1 && target.x < CENTER_X - backward_offset)
        target.x = CENTER_X - backward_offset;
    
    if (self->team == 2 && target.x > CENTER_X + backward_offset)
        target.x = CENTER_X + backward_offset;

    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);
    
    if (lengthVec2(&displacement) > 10) {
        Vec2 normalized = normalize(displacement);
        self->velocity.x = normalized.x * self->talents.agility * MAX_PLAYER_VELOCITY;
        self->velocity.y = normalized.y * self->talents.agility * MAX_PLAYER_VELOCITY;
    }
    else {
        self->velocity = (Vec2){0, 0};
    }

    if (is_out_of_pitch(self->position)) {
        target.x = (self->position.x < PITCH_X) ? PITCH_X : (self->position.x > PITCH_X + PITCH_W) ? PITCH_X + PITCH_W : self->position.x;
        target.y = (self->position.y < PITCH_Y) ? PITCH_Y : (self->position.y > PITCH_Y + PITCH_H) ? PITCH_Y + PITCH_H : self->position.y;  
    }

    verify_velocity(self);
}

static void defender_movement(struct Player *self, Scene *scene) {

    int direction = (self->team == 1 ? 1 : -1);
    Vec2 player_base = get_positions(self->team, self->kit);
    player_base.x = player_base.x + direction * 100;
    Vec2 target = player_base;
    Vec2 goal_center;
    goal_center.x = (self->team == 1 ? PITCH_X : PITCH_X + PITCH_W);
    goal_center.y = CENTER_Y;

    int defense_offset = 100;

    float chase_distance = 400;
    float block_distance = 200;

    struct Ball *ball = scene->ball;
    float d = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
    
    // logic
    
    if (!opponent_half(scene, self->team)) {
        if (d < block_distance) {
            target = ball->position;
        }
        else {
            Vec2 direction;
            vec2_sub(&direction, &goal_center, &ball->position);

            Vec2 normalized = normalize(direction);

            float offset = 120.0f;
            
            target.x = goal_center.x - normalized.x * offset;
            target.y = goal_center.y - normalized.y * offset;
        }
    }

    else {
        target = player_base;
    }
    
    // own-half clamp

    if (self->team == 1 && target.x > CENTER_X - defense_offset)
        target.x = CENTER_X - defense_offset - 20;

    if (self->team == 2 && target.x < CENTER_X + defense_offset)
        target.x = CENTER_X + defense_offset + 20;

    // pitch clamp

    if (is_out_of_pitch(self->position)) {
        target.x = (self->position.x < PITCH_X) ? PITCH_X : (self->position.x > PITCH_X + PITCH_W) ? PITCH_X + PITCH_W : self->position.x;
        target.y = (self->position.y < PITCH_Y) ? PITCH_Y : (self->position.y > PITCH_Y + PITCH_H) ? PITCH_Y + PITCH_H : self->position.y;
    }

    // movement
    
    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);

    if (lengthVec2(&displacement) > 10) {
        Vec2 normalized = normalize(displacement);
        self->velocity.x = normalized.x * self->talents.agility * MAX_PLAYER_VELOCITY;
        self->velocity.y = normalized.y * self->talents.agility * MAX_PLAYER_VELOCITY;
    }
    else
        self->velocity = (Vec2){0, 0};

    verify_velocity(self);
}

static void goalkeeper_movement(struct Player *self, Scene *scene) {
    Vec2 goal_center;
    goal_center.x = (self->team == 1 ? PITCH_X : PITCH_X + PITCH_W);
    goal_center.y = CENTER_Y;

    struct Ball *ball = scene->ball;
    
    Vec2 target = goal_center;
    
    float area_radius = 50.0f;
    float catch_radius = 100.0f;

    // position in front of ball

    Vec2 goal_to_ball;
    vec2_sub(&goal_to_ball, &goal_center, &ball->position);

    if (!opponent_half(scene, self->team) && 
        dotProduct(&ball->velocity, &goal_to_ball) > 0) {
        Vec2 direction;
        vec2_sub(&direction, &goal_center, &ball->position);
        
        Vec2 normalized = normalize(direction);

        target.x = goal_center.x - normalized.x * area_radius;
        target.y = goal_center.y - normalized.y * area_radius;
    }

    // clamp radius
    Vec2 bias;
    vec2_sub(&bias, &target, &goal_center);

    if (lengthVec2(&bias) > area_radius) {
        Vec2 normalized_bias = normalize(bias);
        normalized_bias.x *= area_radius;
        normalized_bias.y *= area_radius; 
        vec2_add(&target, &goal_center, &normalized_bias);
    }

    // moevement

    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);

    if (lengthVec2(&displacement) > 3.0f) {
        Vec2 normalized = normalize(displacement);
        self->velocity.x = normalized.x * self->talents.agility * MAX_PLAYER_VELOCITY;
        self->velocity.y = normalized.y * self->talents.agility * MAX_PLAYER_VELOCITY;
    } 

    else {
        self->velocity = (Vec2){0, 0};
    }

    verify_velocity(self);
}

/* Roles state logic */
static void striker_change_state(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    Vec2 opponent_goal;
    opponent_goal.x = (self->team == 1 ? PITCH_X + PITCH_W : PITCH_X);
    opponent_goal.y = CENTER_Y;

    Vec2 player_to_ball;
    vec2_sub(&player_to_ball, &ball->position, &self->position);

    Vec2 player_to_goal;
    vec2_sub(&player_to_goal, &opponent_goal, &self->position);

    float interception_range = 120.0f;
    float shooting_range = 350.0f;

    // striker possesses the ball

    if (ball->possessor == self) {
        if (lengthVec2(&player_to_goal) < shooting_range) 
            self->state = SHOOTING;
        else
            self->state = MOVING;
        return;
    }

    // loose ball

    if (ball->possessor == NULL && lengthVec2(&player_to_ball) < interception_range) {
        self->state = INTERCEPTING;
        return;
    }

    // opponent possesses the ball

    if (ball->possessor->team != self->team) {
        if (lengthVec2(&player_to_ball) < interception_range)
            self->state = INTERCEPTING;
        else
            self->state = MOVING;
        return;
    }

    // teammate possesses the ball

    else {
        self->state = MOVING;
        return;
    }
}

static void defender_change_state(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    Vec2 player_to_ball;
    vec2_sub(&player_to_ball, &ball->position, &self->position);

    float interception_range = 120.0f;

    // loose ball

    if (ball->possessor == NULL && lengthVec2(&player_to_ball) < interception_range) {
        self->state = INTERCEPTING;            
        return;
    }

    // defender possesses the ball

    if (ball->possessor == self) {
        self->state = SHOOTING;
        return;
    }

    // opponent possesses the ball in own half 

    if (ball->possessor->team != self->team && !opponent_half(scene, self->team)) {
        if (lengthVec2(&player_to_ball) < interception_range)
            self->state = INTERCEPTING;
        else    
            self->state = MOVING;
            
        return;
    }

    // ball in own half but far 

    if (!opponent_half(scene, self->team)) {
        self->state = MOVING;
        return;
    }

    // ball in opponent half

    self->state = MOVING;
}

static void goalkeeper_change_state(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    Vec2 player_to_ball;
    vec2_sub(&player_to_ball, &ball->position, &self->position);

    float interception_range = 50.0f;

    if (ball->possessor == NULL && lengthVec2(&player_to_ball) < interception_range) {
        self->state = INTERCEPTING;
        return;
    }

    if (ball->possessor == self) {
        self->state = SHOOTING;
        return;
    }

    if (!opponent_half(scene, self->team)) {
        self->state = MOVING;
        return;
    }

    self->state = MOVING;
}


/* Team 1 movement logic */
void movement_logic_1_0(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_1_1(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_1_2(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_1_3(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_1_4(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_1_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* Team 2 movement logic */
void movement_logic_2_0(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_2_1(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_2_2(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_2_3(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_2_4(struct Player *self, struct Scene *scene) { (void)scene; }
void movement_logic_2_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* Team 1 shooting logic */
void shooting_logic_1_0(struct Player *self, struct Scene *scene) {
    // THE CODE BELOW IS A HINT ON HOW TO CHECK IF IT IS KICK-OFF
    struct Ball *ball = scene->ball;
    if (ball->position.x == CENTER_X &&
        ball->position.y == CENTER_Y &&
        ball->velocity.x == 0.0f &&
        ball->velocity.y == 0.0f
    )       // it is kick-off, pass to your own half
        ball->velocity.x = (self->team == 1)? -350.0f: 350.0f;
    else {  // it is not kick-off, let's play air hockey!
        ball->velocity.x = 8350.0f;
        ball->velocity.y = 8350.0f;
    }

 }


void shooting_logic_1_1(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_1_2(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_1_3(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_1_4(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_1_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* Team 2 shooting logic */
void shooting_logic_2_0(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_2_1(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_2_2(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_2_3(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_2_4(struct Player *self, struct Scene *scene) { (void)scene; }
void shooting_logic_2_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* Team 1 change_state logic */
void change_state_logic_1_0(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_1_1(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_1_2(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_1_3(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_1_4(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_1_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* Team 2 change_state logic */
void change_state_logic_2_0(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_2_1(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_2_2(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_2_3(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_2_4(struct Player *self, struct Scene *scene) { (void)scene; }
void change_state_logic_2_5(struct Player *self, struct Scene *scene) { (void)scene; }

/* -------------------------------------------------------------------------
 * Lookup tables for factory
 * ------------------------------------------------------------------------- */
static PlayerLogicFn team1_movement[6] = {
    movement_logic_1_0, movement_logic_1_1, movement_logic_1_2,
    movement_logic_1_3, movement_logic_1_4, movement_logic_1_5
};

static PlayerLogicFn team2_movement[6] = {
    movement_logic_2_0, movement_logic_2_1, movement_logic_2_2,
    movement_logic_2_3, movement_logic_2_4, movement_logic_2_5
};

static PlayerLogicFn team1_shooting[6] = {
    shooting_logic_1_0, shooting_logic_1_1, shooting_logic_1_2,
    shooting_logic_1_3, shooting_logic_1_4, shooting_logic_1_5
};

static PlayerLogicFn team2_shooting[6] = {
    shooting_logic_2_0, shooting_logic_2_1, shooting_logic_2_2,
    shooting_logic_2_3, shooting_logic_2_4, shooting_logic_2_5
};

static PlayerLogicFn team1_change_state[6] = {
    change_state_logic_1_0, change_state_logic_1_1, change_state_logic_1_2,
    change_state_logic_1_3, change_state_logic_1_4, change_state_logic_1_5
};

static PlayerLogicFn team2_change_state[6] = {
    change_state_logic_2_0, change_state_logic_2_1, change_state_logic_2_2,
    change_state_logic_2_3, change_state_logic_2_4, change_state_logic_2_5
};

/* -------------------------------------------------------------------------
 * Factory functions
 * ------------------------------------------------------------------------- */
PlayerLogicFn get_movement_logic(int team, int kit) {
    if (coach_both_teams) return team1_movement[kit];
    return (team == 1) ? team1_movement[kit] : team2_movement[kit];
}

PlayerLogicFn get_shooting_logic(int team, int kit) {
    if (coach_both_teams) return team1_shooting[kit];
    return (team == 1) ? team1_shooting[kit] : team2_shooting[kit];
}

PlayerLogicFn get_change_state_logic(int team, int kit) {
    if (coach_both_teams) return team1_change_state[kit];
    return (team == 1) ? team1_change_state[kit] : team2_change_state[kit];
}

/* -------------------------------------------------------------------------
 * TALENTS
 *  TODO 2: Replace these default values with your desired skill points.
 * ------------------------------------------------------------------------- */
/* Team 1 */
static struct Talents team1_talents[6] = {
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
};

/* Team 2 */
static struct Talents team2_talents[6] = {
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
    {5, 5, 5, 5},
};

struct Talents get_talents(int team, int kit) {
    if (coach_both_teams) return team1_talents[kit];
    return (team == 1) ? team1_talents[kit] : team2_talents[kit];
}


/* -------------------------------------------------------------------------
 * Positioning
 *  TODO 3: Decide players positions at kick-off.
 *        Players must stay on their half, outside the center circle.
 *        Keep in mind that the kick-off team's first player will automatically
 *             be placed at the center of the pitch.
 * ------------------------------------------------------------------------- */
/* Team 1 */
static struct Vec2 team1_positions[6] = {
    {350, CENTER_Y},
    {200, CENTER_Y+100},
    {200, CENTER_Y-100},
    {300, CENTER_Y-150},
    {75, CENTER_Y},
    {300, CENTER_Y+150},
};

/* Team 2 */
static struct Vec2 team2_positions[6] = {
    {650, CENTER_Y},
    {800, CENTER_Y+100},
    {800, CENTER_Y-100},
    {700, CENTER_Y-150},
    {925, CENTER_Y},
    {700, CENTER_Y+150},
};

struct Vec2 get_positions(int team, int kit) {
    return (team == 1) ? team1_positions[kit] : team2_positions[kit];
}
