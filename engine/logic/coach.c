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

bool coach_both_teams = true;

/* Utilities */
bool is_path_clear(Vec2 start, Vec2 end, Scene *scene, int my_team);
bool is_closest_player_to_ball(Player *self, Scene *scene);
bool is_ball_out_and_stopped(Scene *scene);
bool is_out_of_pitch(struct Vec2 position);
bool opponent_half(Scene *scene, int team);

int kickoff_logic(Player *self, Scene *scene);
int pass_logic(Player *self, Scene *scene);
int out_logic(Player *self, Scene *scene);

float point_to_line(Vec2 a, Vec2 b, Vec2 p);
struct Vec2 normalize(struct Vec2 a);

void verify_velocity(Player *player);

/* Roles movement logic */
static void striker_movement(struct Player *self, Scene *scene);
static void defender_movement(struct Player *self, Scene *scene);
static void goalkeeper_movement(struct Player *self, Scene *scene);

/* Roles state logic */
static void striker_change_state(struct Player *self, Scene *scene);
static void defender_change_state(struct Player *self, Scene *scene);
static void goalkeeper_change_state(struct Player *self, Scene *scene);

/* Roles shooting logic*/
static void striker_shooting(struct Player *self, Scene *scene);
static void defender_shooting(struct Player *self, Scene *scene);
static void goalkeeper_shooting(struct Player *self, Scene *scene);

/*---------------- Implementing the functions ----------------*/

/* Utilities */
bool is_path_clear(Vec2 start, Vec2 end, Scene *scene, int my_team) {

    float block_radius = 45.0f; 
    
    for (int i = 0; i < PLAYER_COUNT; ++i) { 
        Player *opp = (my_team == 1) ? scene->second_team->players[i] : scene->first_team->players[i];
        if (!opp) continue;
        
        Vec2 ab = { end.x - start.x, end.y - start.y };
        Vec2 ap = { opp->position.x - start.x, opp->position.y - start.y };
        
        float length_sq = ab.x * ab.x + ab.y * ab.y;
        if (length_sq == 0.0f) continue;
        
        float m = dotProduct(&ap, &ab) / length_sq;
        
        if (m < 0.0f || m > 1.0f) continue;
        
        Vec2 closest = { start.x + m * ab.x, start.y + m * ab.y };
        float dist = hypotf(opp->position.x - closest.x, opp->position.y - closest.y);
        
        if (dist < block_radius) {
            return false;
        }
    }
    return true;
}

bool is_closest_player_to_ball(Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;
    float my_dist = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
    
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if (i == 4) continue;
        
        Player *teammate = (self->team == 1 ? scene->first_team->players[i] : scene->second_team->players[i]);
        if (teammate && teammate != self) {
            float dist = hypotf(ball->position.x - teammate->position.x, ball->position.y - teammate->position.y);
            if (dist < my_dist) {
                return false;
            }
        }
    }
    return true;
}

bool is_ball_out_and_stopped(Scene *scene) {
    struct Ball *ball = scene->ball;
    return (ball->velocity.x == 0.0f && ball->velocity.y == 0.0f &&
           (ball->position.x <= PITCH_X || ball->position.x >= PITCH_X + PITCH_W ||
            ball->position.y <= PITCH_Y || ball->position.y >= PITCH_Y + PITCH_H));
}

bool is_out_of_pitch(struct Vec2 position) {
    return position.x < PITCH_X || position.x > PITCH_X + PITCH_W ||
           position.y < PITCH_Y || position.y > PITCH_Y + PITCH_H;
}

bool opponent_half(Scene *scene, int team) {
    struct Ball *ball = scene->ball;
    if (team == 1) {
        return (ball->position.x >= CENTER_X);
    }
    else if (team == 2) {
        return (ball->position.x < CENTER_X);
    }
    return false;
}

int kickoff_logic(Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;
    
    Vec2 ball_to_center;
    ball_to_center.x = ball->position.x - CENTER_X;
    ball_to_center.y = ball->position.y - CENTER_Y;

    if (lengthVec2(&ball_to_center) <= 15.0f && lengthVec2(&ball->velocity) <= 1.0f) {
        
        float pass_speed = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
        
        float forward = (self->team == 1 ? 1.0f : -1.0f);
        
        Player *best_target = NULL;
        float min_distance = 999999.0f;
        
        for (int i = 0; i < PLAYER_COUNT; i++) {
            struct Player *teammate = (self->team == 1 ? scene->first_team->players[i] : scene->second_team->players[i]);
            
            if (!teammate || teammate == self) continue;
            
            if ((teammate->position.x - self->position.x) * forward < 0) {
                Vec2 diff;
                vec2_sub(&diff, &teammate->position, &self->position);
                float dist = lengthVec2(&diff);
                
                if (dist < min_distance) {
                    min_distance = dist;
                    best_target = teammate;
                }
            }
        }
        
        if (best_target != NULL) {
            Vec2 direction;
            vec2_sub(&direction, &best_target->position, &self->position);
            Vec2 normalized = normalize(direction);
            
            ball->velocity.x = normalized.x * pass_speed;
            ball->velocity.y = normalized.y * pass_speed;
        } 
        else {
            ball->velocity.x = -forward * pass_speed;
            ball->velocity.y = 0.0f;
        }
        
        return 1;
    }
    return 0;
}

int pass_logic(Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    float max_ball_speed_per_player = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
    
    float forward = (self->team == 1 ? 1.0f : -1.0f);

    for (int i = 0; i < PLAYER_COUNT; i++) {
        struct Player *teammate = (self->team == 1 ? scene->first_team->players[i] : scene->second_team->players[i]);
        if (!teammate || teammate == self) continue;
        if ((teammate->position.x - self->position.x) * forward <= 0) continue;

        int is_obstacle = 0;
        for (int j = 0; j < PLAYER_COUNT; j++) {
            struct Player *opponent = (self->team == 1 ? scene->second_team->players[j] : scene->first_team->players[j]);
            if (!opponent) continue;

            float distance = point_to_line(self->position, teammate->position, opponent->position);
            if (distance < 20.0f) {
                is_obstacle = 1;
                break;
            }
        }

        if (!is_obstacle) {
            Vec2 direction;
            vec2_sub(&direction, &teammate->position, &self->position);
            Vec2 normalized = normalize(direction);

            ball->velocity.x = normalized.x * max_ball_speed_per_player;
            ball->velocity.y = normalized.y * max_ball_speed_per_player;
            return 1;
        }
    }
    return 0;
}

int out_logic(Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    float max_ball_speed_per_player = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;

    if (ball->velocity.x == 0.0f && ball->velocity.y == 0.0f &&
        (ball->position.x <= PITCH_X ||
         ball->position.x >= PITCH_X + PITCH_W ||
         ball->position.y <= PITCH_Y ||
         ball->position.y >= PITCH_Y + PITCH_H)) {

            Vec2 direction;
            direction.x = CENTER_X - ball->position.x;
            direction.y = CENTER_Y - ball->position.y;

            Vec2 normalized = normalize(direction);

            ball->velocity.x = normalized.x * max_ball_speed_per_player;
            ball->velocity.y = normalized.y * max_ball_speed_per_player;
            return 1;
    }
    return 0;    
}

float point_to_line(Vec2 a, Vec2 b, Vec2 p) {
    Vec2 ab;
    vec2_sub(&ab, &b, &a);

    Vec2 ap;
    vec2_sub(&ap, &p, &a);

    float ab_len2 = ab.x * ab.x + ab.y * ab.y;
    
    if (ab_len2 < 0.0001f) {
        return lengthVec2(&ap);
    }
    
    float m = dotProduct(&ab, &ap) / ab_len2;

    if (m < 0.0f) m = 0.0f;
    if (m > 1.0f) m = 1.0f;
    
    Vec2 leg;
    leg.x = a.x + ab.x * m;
    leg.y = a.y + ab.y * m;

    Vec2 distance;
    vec2_sub(&distance, &p, &leg);

    return lengthVec2(&distance); 
}

struct Vec2 normalize(struct Vec2 a) {
    struct Vec2 res = {0.0f, 0.0f};
    float len = lengthVec2(&a);
    if (len > 0.0001f) {
        res.x = a.x / len;
        res.y = a.y / len;
    }
    return res;
}

void verify_velocity(Player *player) {
    float limit = ((float)player->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY;

    if (fabs(player->velocity.x) > limit) {
        player->velocity.x = (player->velocity.x > 0 ? limit : -limit);
    }
    if (fabs(player->velocity.y) > limit) {
        player->velocity.y = (player->velocity.y > 0 ? limit : -limit);
    } 
}

/* Roles movement logic */
static void striker_movement(struct Player *self, Scene *scene) {
 
    struct Ball *ball = scene->ball;
 
    if (ball->possessor == self) {
        int fwd = (self->team == 1 ? 1 : -1);
        float speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY;
 
        self->velocity.x = (float)fwd * speed;
        self->velocity.y = (CENTER_Y - self->position.y) * 0.2f;
 
        verify_velocity(self);
        return;
    }
 
    int direction = (self->team == 1 ? 1 : -1);
    Vec2 player_base = get_positions(self->team, self->kit);
    player_base.x = player_base.x + direction * 200.0f;
    Vec2 target = player_base;
    
    float vertical_offset = get_positions(self->team, self->kit).y - CENTER_Y;
    float backward_offset = 200.0f;
 
    float chase_distance = 1500.0f; 
    float press_distance = 600.0f; 
    
    bool am_i_closest = is_closest_player_to_ball(self, scene); 
    bool am_i_thrower = false;
 
    if (is_ball_out_and_stopped(scene)) {
        float dist_to_ball = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
        
        bool absolute_closest = true;
        for (int i = 0; i < PLAYER_COUNT; i++) {
            Player *opp = (self->team == 1) ? scene->second_team->players[i] : scene->first_team->players[i];
            if (opp) {
                float opp_d = hypotf(ball->position.x - opp->position.x, ball->position.y - opp->position.y);
                if (opp_d < dist_to_ball) {
                    absolute_closest = false;
                    break;
                }
            }
        }
        am_i_thrower = (am_i_closest && absolute_closest);
 
        if (ball->possessor != self && !am_i_thrower && dist_to_ball < 150.0f) {
            Vec2 center = {CENTER_X, CENTER_Y};
            Vec2 away_dir;
            vec2_sub(&away_dir, &center, &ball->position); 
            Vec2 normalized = normalize(away_dir);
            float speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY * 0.8f;
            self->velocity.x = normalized.x * speed;
            self->velocity.y = normalized.y * speed;
            return; 
        }
    }
    
    bool is_chasing_ball = false; 
 
    bool ball_coming_to_me = false;
    if (ball->possessor == NULL && lengthVec2(&ball->velocity) > 2.0f) {
        Vec2 ball_to_player;
        vec2_sub(&ball_to_player, &self->position, &ball->position);
        Vec2 m_vel = normalize(ball->velocity);
        Vec2 m_dir = normalize(ball_to_player);
        if (dotProduct(&m_vel, &m_dir) > 0.8f) { 
            ball_coming_to_me = true;
        }
    }
    
    if (ball->possessor == NULL) {
        float d = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
        
        if (is_ball_out_and_stopped(scene)) {
            if (am_i_thrower) {
                 target = ball->position; 
                 is_chasing_ball = true;
            } 
            else {
                 target = player_base; 
                 is_chasing_ball = false;
            }
        } 
        else if ((d < chase_distance && am_i_closest) || ball_coming_to_me) {
            target = ball->position;
            is_chasing_ball = true; 
        }
        else {
            float forward_push = 200.0f;
            target.x = ball->position.x + (direction * forward_push);
            target.y = CENTER_Y + vertical_offset;
        }
    }
    else if (ball->possessor->team == self->team) {
        float forward_push = 120.0f; 
        target.x = ball->possessor->position.x + (direction * forward_push);
        target.y = CENTER_Y + vertical_offset; 
        
        float goal_x = (self->team == 1) ? PITCH_X + PITCH_W : PITCH_X;
        if (self->team == 1 && target.x > goal_x - 150.0f) target.x = goal_x - 150.0f;
        if (self->team == 2 && target.x < goal_x + 150.0f) target.x = goal_x + 150.0f;
    }
    else {
        float d = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
        if ((d < press_distance || !opponent_half(scene, self->team)) && am_i_closest) {
            target = ball->position; 
            is_chasing_ball = true; 
        } 
        else {
            target.x = CENTER_X; 
            target.y = ball->position.y + vertical_offset;
        }
    }
 
    if (!is_chasing_ball) {
        if (self->team == 1 && target.x < CENTER_X - backward_offset) target.x = CENTER_X - backward_offset;
        if (self->team == 2 && target.x > CENTER_X + backward_offset) target.x = CENTER_X + backward_offset;
    }
 
    target.x = fmaxf((float)PITCH_X, fminf(target.x, (float)(PITCH_X + PITCH_W)));
    target.y = fmaxf((float)PITCH_Y, fminf(target.y, (float)(PITCH_Y + PITCH_H)));
 
    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);
    
    if (lengthVec2(&displacement) > 10.0f) {
        Vec2 normalized = normalize(displacement);
        float speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY; 
        self->velocity.x = normalized.x * speed;
        self->velocity.y = normalized.y * speed;
    } 
    else {
        self->velocity = (Vec2){0, 0};
    }
 
    if (is_out_of_pitch(self->position) && !am_i_thrower) {
        Vec2 safe_pos = self->position;
        safe_pos.x = fmaxf(PITCH_X + 15.0f, fminf(safe_pos.x, PITCH_X + PITCH_W - 15.0f));
        safe_pos.y = fmaxf(PITCH_Y + 15.0f, fminf(safe_pos.y, PITCH_Y + PITCH_H - 15.0f));
        
        Vec2 ret_disp;
        vec2_sub(&ret_disp, &safe_pos, &self->position);
        Vec2 ret_norm = normalize(ret_disp);
        float max_speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY;
        
        self->velocity.x = ret_norm.x * max_speed;
        self->velocity.y = ret_norm.y * max_speed;
    }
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
    float block_distance = 600.0f; 

    struct Ball *ball = scene->ball;
    float d = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
    bool is_chasing = false; 
    bool am_i_closest = is_closest_player_to_ball(self, scene);
    bool am_i_thrower = false;

    if (is_ball_out_and_stopped(scene)) {
        float dist_to_ball = hypotf(ball->position.x - self->position.x, ball->position.y - self->position.y);
        
        bool absolute_closest = true;
        for (int i = 0; i < PLAYER_COUNT; i++) {
            Player *opp = (self->team == 1) ? scene->second_team->players[i] : scene->first_team->players[i];
            if (opp) {
                float opp_d = hypotf(ball->position.x - opp->position.x, ball->position.y - opp->position.y);
                if (opp_d < dist_to_ball) {
                    absolute_closest = false;
                    break;
                }
            }
        }
        am_i_thrower = (am_i_closest && absolute_closest);

        if (ball->possessor != self && !am_i_thrower && dist_to_ball < 150.0f) {
            Vec2 center = {CENTER_X, CENTER_Y};
            Vec2 away_dir;
            vec2_sub(&away_dir, &center, &ball->position); 
            Vec2 normalized = normalize(away_dir);
            float speed = ((float)self->talents.agility / (float)(MAX_TALENT_PER_SKILL)) * MAX_PLAYER_VELOCITY * 0.8f;
            self->velocity.x = normalized.x * speed;
            self->velocity.y = normalized.y * speed;
            return;
        }
    }

    if (!opponent_half(scene, self->team)) {
        if (d < block_distance && am_i_closest) {
            target = ball->position;
            is_chasing = true;
        } 
        else {
            bool am_i_primary_blocker = true;
            int partner_kit = (self->kit == 1) ? 2 : 1;
            Player *partner = (self->team == 1) ? scene->first_team->players[partner_kit] : scene->second_team->players[partner_kit];
            
            if (partner != NULL) {
                float partner_dist = hypotf(ball->position.x - partner->position.x, ball->position.y - partner->position.y);
                if (partner_dist < d || (partner_dist == d && self->kit == 2)) {
                    am_i_primary_blocker = false;
                }
            }

            Vec2 dir;
            vec2_sub(&dir, &goal_center, &ball->position);
            Vec2 normalized = normalize(dir);
            
            if (am_i_primary_blocker) {
                float offset = 180.0f; 
                target.x = goal_center.x - normalized.x * offset;
                target.y = goal_center.y - normalized.y * offset;
            } 
            else {
                float depth_offset = 80.0f; 
                float lateral_spread = 90.0f; 
                
                Vec2 perp = {-normalized.y, normalized.x};
                float spread_direction = (self->kit == 1) ? 1.0f : -1.0f;
                
                target.x = goal_center.x - normalized.x * depth_offset + perp.x * lateral_spread * spread_direction;
                target.y = goal_center.y - normalized.y * depth_offset + perp.y * lateral_spread * spread_direction;
            }
        }
    } 
    else {
        target = player_base; 
    }
    
    if (!is_chasing) {
        if (self->team == 1 && target.x > CENTER_X - defense_offset) target.x = CENTER_X - defense_offset - 20;
        if (self->team == 2 && target.x < CENTER_X + defense_offset) target.x = CENTER_X + defense_offset + 20;
    }

    target.x = fmaxf((float)PITCH_X, fminf(target.x, (float)(PITCH_X + PITCH_W)));
    target.y = fmaxf((float)PITCH_Y, fminf(target.y, (float)(PITCH_Y + PITCH_H)));
    
    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);
    
    if (lengthVec2(&displacement) > 10.0f) {
        Vec2 normalized = normalize(displacement);
        float speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY; 
        self->velocity.x = normalized.x * speed;
        self->velocity.y = normalized.y * speed;
    } 
    else {
        self->velocity = (Vec2){0, 0};
    }

    if (is_out_of_pitch(self->position) && !am_i_thrower) {
        Vec2 safe_pos = self->position;
        safe_pos.x = fmaxf(PITCH_X + 15.0f, fminf(safe_pos.x, PITCH_X + PITCH_W - 15.0f));
        safe_pos.y = fmaxf(PITCH_Y + 15.0f, fminf(safe_pos.y, PITCH_Y + PITCH_H - 15.0f));
        
        Vec2 ret_disp;
        vec2_sub(&ret_disp, &safe_pos, &self->position);
        Vec2 ret_norm = normalize(ret_disp);
        float max_speed = ((float)self->talents.agility / (float)(MAX_TALENT_PER_SKILL)) * MAX_PLAYER_VELOCITY;
        
        self->velocity.x = ret_norm.x * max_speed;
        self->velocity.y = ret_norm.y * max_speed;
    }

    verify_velocity(self);
}

static void goalkeeper_movement(struct Player *self, Scene *scene) {
    Vec2 goal_center;
    goal_center.x = (self->team == 1 ? PITCH_X : PITCH_X + PITCH_W);
    goal_center.y = CENTER_Y;

    struct Ball *ball = scene->ball;
    Vec2 target = goal_center;
    float area_radius = 50.0f;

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

    Vec2 bias;
    vec2_sub(&bias, &target, &goal_center);

    if (lengthVec2(&bias) > area_radius) {
        Vec2 normalized_bias = normalize(bias);
        normalized_bias.x *= area_radius;
        normalized_bias.y *= area_radius; 
        vec2_add(&target, &goal_center, &normalized_bias);
    }

    Vec2 displacement;
    vec2_sub(&displacement, &target, &self->position);
    
    if (lengthVec2(&displacement) > 5.0f) {
        Vec2 normalized = normalize(displacement);
        float speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY; 
        self->velocity.x = normalized.x * speed;
        self->velocity.y = normalized.y * speed;
    } 
    else {
        self->velocity = (Vec2){0, 0};
    }

    if (is_out_of_pitch(self->position)) {
        Vec2 safe_pos = self->position;
        safe_pos.x = fmaxf(PITCH_X + 15.0f, fminf(safe_pos.x, PITCH_X + PITCH_W - 15.0f));
        safe_pos.y = fmaxf(PITCH_Y + 15.0f, fminf(safe_pos.y, PITCH_Y + PITCH_H - 15.0f));
        
        Vec2 ret_disp;
        vec2_sub(&ret_disp, &safe_pos, &self->position);
        Vec2 ret_norm = normalize(ret_disp);
        float max_speed = ((float)self->talents.agility / (float)MAX_TALENT_PER_SKILL) * MAX_PLAYER_VELOCITY;
        
        self->velocity.x = ret_norm.x * max_speed;
        self->velocity.y = ret_norm.y * max_speed;
    }

    verify_velocity(self);
}

/* Roles state logic */
static void striker_change_state(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;
 
    Vec2 player_to_ball;
    vec2_sub(&player_to_ball, &ball->position, &self->position);
 
    float interception_range = 50.0f;
 
    if (ball->possessor == self) {
 
        Vec2 btc = { ball->position.x - CENTER_X, ball->position.y - CENTER_Y };
        if (lengthVec2(&btc) <= 15.0f && lengthVec2(&ball->velocity) <= 1.0f) {
            self->state = SHOOTING;
            return;
        }
 
        if (ball->velocity.x == 0.0f && ball->velocity.y == 0.0f &&
            (ball->position.x <= PITCH_X || ball->position.x >= PITCH_X + PITCH_W ||
             ball->position.y <= PITCH_Y  || ball->position.y >= PITCH_Y + PITCH_H)) {
            self->state = SHOOTING;
            return;
        }
 
        float goal_x = (self->team == 1 ? PITCH_X + PITCH_W : PITCH_X);
        Vec2 goal = { goal_x, CENTER_Y };
        float dist_to_goal = hypotf(goal.x - self->position.x, goal.y - self->position.y);
 
        if (dist_to_goal < 145.0f ||(dist_to_goal < 250.0f && is_path_clear(self->position, goal, scene, self->team))) {
            self->state = SHOOTING;
            return;
        }
 
        int forward = (self->team == 1 ? 1 : -1);
        for (int i = 0; i < PLAYER_COUNT; i++) {
            Player *tm = (self->team == 1 ? scene->first_team->players[i] : scene->second_team->players[i]);
            if (!tm || tm == self || tm->kit == 4) continue;
 
            bool is_ahead = (tm->position.x - self->position.x) * (float)forward > 0.0f;
            bool is_diagonal = fabs(tm->position.y - self->position.y) > 80.0f;
 
            if (is_ahead && is_diagonal && is_path_clear(self->position, tm->position, scene, self->team)) {
                self->state = SHOOTING;
                return;
            }
        }

        self->state = MOVING;
        return;
    }
 
    if (ball->possessor == NULL && lengthVec2(&player_to_ball) < interception_range) {
        self->state = INTERCEPTING;
        return;
    }
 
    if (ball->possessor != NULL && ball->possessor->team != self->team) {
        if (lengthVec2(&player_to_ball) < interception_range)
            self->state = INTERCEPTING;
        else
            self->state = MOVING;
        return;
    }
 
    self->state = MOVING;
}

static void defender_change_state(struct Player *self, Scene *scene) {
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

    if (ball->possessor != NULL && ball->possessor->team != self->team && !opponent_half(scene, self->team)) {
        if (lengthVec2(&player_to_ball) < interception_range)
            self->state = INTERCEPTING;
        else    
            self->state = MOVING;
            
        return;
    }

    if (!opponent_half(scene, self->team)) {
        self->state = MOVING;
        return;
    }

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

/* Roles shooting logic*/
static void striker_shooting(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;
    if (ball->possessor != self) return;
    if (kickoff_logic(self, scene)) return;
    if (out_logic(self, scene)) return;
 
    float goal_x = (self->team == 1 ? PITCH_X + PITCH_W : PITCH_X);
    Vec2 goal = {goal_x, CENTER_Y};
    float dist_to_goal = hypotf(goal.x - self->position.x, goal.y - self->position.y);
    int forward = (self->team == 1 ? 1 : -1);
 
    if (dist_to_goal < 145.0f ||(dist_to_goal < 250 && is_path_clear(self->position, goal, scene, self->team))) {
        Vec2 dir;
        vec2_sub(&dir, &goal, &self->position);
        Vec2 norm = normalize(dir);
        float power = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
        ball->velocity.x = norm.x * power;
        ball->velocity.y = norm.y * power;
        return;
    }
 
    for (int i = 0; i < PLAYER_COUNT; i++) {
        Player *teammate = (self->team == 1 ? scene->first_team->players[i] : scene->second_team->players[i]);
        if (!teammate || teammate == self || teammate->kit == 4) continue;
 
        bool is_ahead = (teammate->position.x - self->position.x) * (float)forward > 0.0f;
        bool is_diagonal = fabs(teammate->position.y - self->position.y) > 80.0f;
 
        if (is_ahead && is_diagonal && is_path_clear(self->position, teammate->position, scene, self->team)) {
            Vec2 dir;
            vec2_sub(&dir, &teammate->position, &self->position);
            Vec2 norm = normalize(dir);
            float pass_power = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
            ball->velocity.x = norm.x * pass_power;
            ball->velocity.y = norm.y * pass_power;
            return;
        }
    }

    return;
}

static void defender_shooting(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;

    float max_ball_speed_per_player = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
    float forward = (self->team == 1 ? 1.0f : -1.0f);
    
    if (ball->possessor != self) return;
    if (kickoff_logic(self, scene)) return;
    if (out_logic(self, scene)) return;
    if (pass_logic(self, scene)) return;

    ball->velocity.x = forward * max_ball_speed_per_player;
    ball->velocity.y = 0.1f;
}

static void goalkeeper_shooting(struct Player *self, Scene *scene) {
    struct Ball *ball = scene->ball;
    
    float max_ball_speed_per_player = ((float)self->talents.shooting / (float)MAX_TALENT_PER_SKILL) * MAX_BALL_VELOCITY;
    float forward = (self->team == 1 ? 1.0f : -1.0f);

    if (ball->possessor != self) return;
    if (kickoff_logic(self, scene)) return;
    if (out_logic(self, scene)) return;
    if (pass_logic(self, scene)) return;

    ball->velocity.x = forward * max_ball_speed_per_player;
    ball->velocity.y = forward * 0.3f * max_ball_speed_per_player;
}

/* Team 1 movement logic */
void movement_logic_1_0(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}
void movement_logic_1_1(struct Player *self, struct Scene *scene) { defender_movement(self, scene);}
void movement_logic_1_2(struct Player *self, struct Scene *scene) { defender_movement(self, scene);}
void movement_logic_1_3(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}
void movement_logic_1_4(struct Player *self, struct Scene *scene) { goalkeeper_movement(self, scene);}
void movement_logic_1_5(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}

/* Team 2 movement logic */
void movement_logic_2_0(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}
void movement_logic_2_1(struct Player *self, struct Scene *scene) { defender_movement(self, scene);}
void movement_logic_2_2(struct Player *self, struct Scene *scene) { defender_movement(self, scene);}
void movement_logic_2_3(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}
void movement_logic_2_4(struct Player *self, struct Scene *scene) { goalkeeper_movement(self, scene);}
void movement_logic_2_5(struct Player *self, struct Scene *scene) { striker_movement(self, scene);}

/* Team 1 shooting logic */
void shooting_logic_1_0(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}
void shooting_logic_1_1(struct Player *self, struct Scene *scene) { defender_shooting(self, scene);}
void shooting_logic_1_2(struct Player *self, struct Scene *scene) { defender_shooting(self, scene);}
void shooting_logic_1_3(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}
void shooting_logic_1_4(struct Player *self, struct Scene *scene) { goalkeeper_shooting(self, scene);}
void shooting_logic_1_5(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}

/* Team 2 shooting logic */
void shooting_logic_2_0(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}
void shooting_logic_2_1(struct Player *self, struct Scene *scene) { defender_shooting(self, scene);}
void shooting_logic_2_2(struct Player *self, struct Scene *scene) { defender_shooting(self, scene);}
void shooting_logic_2_3(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}
void shooting_logic_2_4(struct Player *self, struct Scene *scene) { goalkeeper_shooting(self, scene);}
void shooting_logic_2_5(struct Player *self, struct Scene *scene) { striker_shooting(self, scene);}

/* Team 1 change_state logic */
void change_state_logic_1_0(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}
void change_state_logic_1_1(struct Player *self, struct Scene *scene) { defender_change_state(self, scene);}
void change_state_logic_1_2(struct Player *self, struct Scene *scene) { defender_change_state(self, scene);}
void change_state_logic_1_3(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}
void change_state_logic_1_4(struct Player *self, struct Scene *scene) { goalkeeper_change_state(self, scene);}
void change_state_logic_1_5(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}

/* Team 2 change_state logic */
void change_state_logic_2_0(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}
void change_state_logic_2_1(struct Player *self, struct Scene *scene) { defender_change_state(self, scene);}
void change_state_logic_2_2(struct Player *self, struct Scene *scene) { defender_change_state(self, scene);}
void change_state_logic_2_3(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}
void change_state_logic_2_4(struct Player *self, struct Scene *scene) { goalkeeper_change_state(self, scene);}
void change_state_logic_2_5(struct Player *self, struct Scene *scene) { striker_change_state(self, scene);}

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
 * ------------------------------------------------------------------------- */
/* Team 1 */
static struct Talents team1_talents[6] = {
    {3, 5, 5, 8},
    {7, 6, 2, 5},
    {7, 6, 2, 5},
    {2, 6, 6, 6},
    {6, 2, 2, 7},
    {2, 6, 6, 6},
};

/* Team 2 */
static struct Talents team2_talents[6] = {
    {2, 4, 4, 6},
    {6, 5, 1, 4},
    {6, 5, 1, 4},
    {2, 5, 5, 4},
    {5, 1, 1, 6},
    {2, 5, 5, 4},
};

struct Talents get_talents(int team, int kit) {
    if (coach_both_teams) return team1_talents[kit];
    return (team == 1) ? team1_talents[kit] : team2_talents[kit];
}

/* -------------------------------------------------------------------------
 * Positioning
 * ------------------------------------------------------------------------- */
/* Team 1 */
static struct Vec2 team1_positions[6] = {
    {350, CENTER_Y}, //striker
    {200, CENTER_Y+100}, //defender
    {200, CENTER_Y-100}, //defender
    {300, CENTER_Y-150}, //striker
    {75, CENTER_Y}, // goalkeeper
    {300, CENTER_Y+150}, // striker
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
