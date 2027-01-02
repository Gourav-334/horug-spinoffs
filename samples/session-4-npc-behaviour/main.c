#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug_sequence.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_NPCS 8
#define EVENT_TEXT 40
#define NPC_TRACE 4096

typedef enum { GUARD, MERCHANT, QUEST_GIVER, ARCHETYPE_COUNT } Archetype;

typedef struct {
    char id[32];
    Archetype archetype;
    char state[64];
    char history[HORUG_SEQUENCE_MAX_EVENTS][EVENT_TEXT];
    size_t history_count;
    int stock;
    char refusal_reason[48];
    bool quest_accepted;
    bool quest_started;
    bool objective_completed;
    bool reward_granted;
    char trace[NPC_TRACE];
    size_t trace_used;
} Npc;

typedef struct {
    horug machines[ARCHETYPE_COUNT];
    Npc npcs[MAX_NPCS];
    size_t npc_count;
    int player_gold;
    int merchant_price;
} World;

typedef struct {
    Archetype archetype;
    const char *from;
    const char *event;
    const char *to;
} ReferenceTransition;

static const char *const machine_paths[ARCHETYPE_COUNT] = {
    GUARD_HORG_PATH, MERCHANT_HORG_PATH, QUEST_HORG_PATH
};

static const ReferenceTransition reference_transitions[] = {
    {GUARD,"IDLE","PLAYER_APPROACHED","INVESTIGATE"},
    {GUARD,"IDLE","PATROL_SIGNAL","PATROL"},
    {GUARD,"PATROL","PLAYER_APPROACHED","INVESTIGATE"},
    {GUARD,"PATROL","THREAT_DETECTED","ALERT"},
    {GUARD,"PATROL","PLAYER_LEFT","RETURN"},
    {GUARD,"INVESTIGATE","THREAT_DETECTED","ALERT"},
    {GUARD,"INVESTIGATE","THREAT_CLEARED","RETURN"},
    {GUARD,"INVESTIGATE","PLAYER_LEFT","RETURN"},
    {GUARD,"ALERT","THREAT_CONFIRMED","PURSUE"},
    {GUARD,"ALERT","THREAT_CLEARED","RETURN"},
    {GUARD,"ALERT","PLAYER_LEFT","RETURN"},
    {GUARD,"PURSUE","THREAT_LOST","INVESTIGATE"},
    {GUARD,"PURSUE","THREAT_CLEARED","RETURN"},
    {GUARD,"PURSUE","PLAYER_LEFT","RETURN"},
    {GUARD,"RETURN","PATROL_REACHED","PATROL"},
    {GUARD,"RETURN","PLAYER_APPROACHED","INVESTIGATE"},
    {MERCHANT,"IDLE","PLAYER_APPROACHED","GREET"},
    {MERCHANT,"GREET","TRADE_REQUESTED","TRADE"},
    {MERCHANT,"GREET","PLAYER_LEFT","FAREWELL"},
    {MERCHANT,"TRADE","PURCHASE_SUCCESS","FAREWELL"},
    {MERCHANT,"TRADE","INSUFFICIENT_FUNDS","REFUSE"},
    {MERCHANT,"TRADE","PLAYER_LEFT","FAREWELL"},
    {MERCHANT,"REFUSE","TRADE_REQUESTED","TRADE"},
    {MERCHANT,"REFUSE","PLAYER_LEFT","FAREWELL"},
    {MERCHANT,"FAREWELL","PLAYER_LEFT","IDLE"},
    {QUEST_GIVER,"AVAILABLE","PLAYER_APPROACHED","OFFER_QUEST"},
    {QUEST_GIVER,"OFFER_QUEST","QUEST_ACCEPTED","QUEST_ACCEPTED"},
    {QUEST_GIVER,"OFFER_QUEST","PLAYER_LEFT","AVAILABLE"},
    {QUEST_GIVER,"QUEST_ACCEPTED","QUEST_STARTED","IN_PROGRESS"},
    {QUEST_GIVER,"IN_PROGRESS","OBJECTIVE_COMPLETED","COMPLETED"},
    {QUEST_GIVER,"IN_PROGRESS","PLAYER_LEFT","IN_PROGRESS"},
    {QUEST_GIVER,"COMPLETED","REWARD_GRANTED","REWARD_GRANTED"}
};

static const char *archetype_name(Archetype archetype)
{
    static const char *names[] = {"Guard", "Merchant", "Quest giver"};
    return names[archetype];
}

static bool load_machine(const char *path, horug *machine)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return false; }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return false; }
    char *text = malloc((size_t)size + 1);
    if (!text) { fclose(file); return false; }
    size_t read_count = fread(text, 1, (size_t)size, file);
    bool read_ok = read_count == (size_t)size && ferror(file) == 0;
    fclose(file);
    if (!read_ok) { free(text); return false; }
    text[size] = '\0';
    int status = horug_byte_proc(machine, (char *)path, text, false);
    free(text);
    return machine->states && machine->total_states > 0 &&
           machine->start_state >= 0 && (status == 0 || status == 1);
}

static Npc *add_npc(World *world, const char *id, Archetype archetype,
                    const char *initial_state, int stock)
{
    if (world->npc_count >= MAX_NPCS) return NULL;
    Npc *npc = &world->npcs[world->npc_count++];
    memset(npc, 0, sizeof(*npc));
    snprintf(npc->id, sizeof(npc->id), "%s", id);
    npc->archetype = archetype;
    snprintf(npc->state, sizeof(npc->state), "%s", initial_state);
    npc->stock = stock;
    snprintf(npc->trace, sizeof(npc->trace), "%s (initial state)\n", initial_state);
    npc->trace_used = strlen(npc->trace);
    return npc;
}

static bool world_init(World *world)
{
    memset(world, 0, sizeof(*world));
    world->player_gold = 12;
    world->merchant_price = 5;
    for (int i = 0; i < ARCHETYPE_COUNT; ++i) {
        world->machines[i].start_state = -1;
        world->machines[i].total_states = 0;
        world->machines[i].states = NULL;
    }
    for (int i = 0; i < ARCHETYPE_COUNT; ++i) {
        if (!load_machine(machine_paths[i], &world->machines[i])) return false;
    }
    return add_npc(world, "guard-1", GUARD, "IDLE", 0) &&
           add_npc(world, "guard-2", GUARD, "IDLE", 0) &&
           add_npc(world, "merchant-1", MERCHANT, "IDLE", 1) &&
           add_npc(world, "merchant-empty", MERCHANT, "IDLE", 0) &&
           add_npc(world, "quest-1", QUEST_GIVER, "AVAILABLE", 0);
}

static void world_destroy(World *world)
{
    for (int i = 0; i < ARCHETYPE_COUNT; ++i)
        horug_erase(&world->machines[i], false);
}

static Npc *find_npc(World *world, const char *id)
{
    for (size_t i = 0; i < world->npc_count; ++i)
        if (strcmp(world->npcs[i].id, id) == 0) return &world->npcs[i];
    return NULL;
}

static const char *dialogue(const Npc *npc)
{
    if (npc->archetype == GUARD) {
        if (strcmp(npc->state, "IDLE") == 0) return "The guard watches the road.";
        if (strcmp(npc->state, "PATROL") == 0) return "The route is clear. Continuing patrol.";
        if (strcmp(npc->state, "INVESTIGATE") == 0) return "You there. What happened here?";
        if (strcmp(npc->state, "ALERT") == 0) return "A threat has been reported. Stay back.";
        if (strcmp(npc->state, "PURSUE") == 0) return "Stop! The guard gives chase.";
        return "Returning to the patrol route.";
    }
    if (npc->archetype == MERCHANT) {
        if (strcmp(npc->state, "IDLE") == 0) return "The merchant tends the stall.";
        if (strcmp(npc->state, "GREET") == 0) return "Welcome. Take a look around.";
        if (strcmp(npc->state, "TRADE") == 0) return "Let us check the item and the purse.";
        if (strcmp(npc->state, "REFUSE") == 0)
            return strcmp(npc->refusal_reason, "out of stock") == 0
                ? "Sorry, that item is out of stock."
                : "You do not have enough gold for that item.";
        return "Thank you. Safe travels.";
    }
    if (strcmp(npc->state, "AVAILABLE") == 0) return "I have a task for a willing adventurer.";
    if (strcmp(npc->state, "OFFER_QUEST") == 0) return "Will you accept the quest?";
    if (strcmp(npc->state, "QUEST_ACCEPTED") == 0) return "Good. I will mark the quest as accepted.";
    if (strcmp(npc->state, "IN_PROGRESS") == 0) return "Complete the objective and return.";
    if (strcmp(npc->state, "COMPLETED") == 0) return "The objective is complete. Here is your reward.";
    return "Your reward has been granted. Thank you, adventurer.";
}

static const char *movement_action(const Npc *npc)
{
    if (npc->archetype != GUARD) return "no movement";
    if (strcmp(npc->state, "PATROL") == 0) return "walk patrol route A";
    if (strcmp(npc->state, "INVESTIGATE") == 0) return "move to the reported location";
    if (strcmp(npc->state, "ALERT") == 0) return "hold position and signal nearby guards";
    if (strcmp(npc->state, "PURSUE") == 0) return "follow the simulated threat";
    if (strcmp(npc->state, "RETURN") == 0) return "return to the patrol route";
    return "stand by";
}

static void append_trace(Npc *npc, const char *from, const char *event, const char *to)
{
    if (npc->trace_used >= sizeof(npc->trace)) return;
    int n = snprintf(npc->trace + npc->trace_used, sizeof(npc->trace) - npc->trace_used,
                     "%s --[%s]--> %s\n", from, event, to);
    if (n > 0) {
        size_t added = (size_t)n;
        npc->trace_used += added < sizeof(npc->trace) - npc->trace_used
            ? added : sizeof(npc->trace) - npc->trace_used - 1;
    }
}

static void host_effect(World *world, Npc *npc, const char *event)
{
    if (npc->archetype == MERCHANT && strcmp(event, "PURCHASE_SUCCESS") == 0) {
        world->player_gold -= world->merchant_price;
        if (npc->stock > 0) --npc->stock;
    }
    if (npc->archetype == QUEST_GIVER) {
        if (strcmp(event, "QUEST_ACCEPTED") == 0) npc->quest_accepted = true;
        if (strcmp(event, "QUEST_STARTED") == 0) npc->quest_started = true;
        if (strcmp(event, "OBJECTIVE_COMPLETED") == 0) npc->objective_completed = true;
        if (strcmp(event, "REWARD_GRANTED") == 0) npc->reward_granted = true;
    }
}

static bool npc_event(World *world, Npc *npc, const char *event, bool quiet)
{
    if (npc->history_count >= HORUG_SEQUENCE_MAX_EVENTS) {
        if (!quiet) printf("REJECTED %s: this NPC's event history is full.\n", event);
        return false;
    }
    const char *candidate[HORUG_SEQUENCE_MAX_EVENTS];
    for (size_t i = 0; i < npc->history_count; ++i) candidate[i] = npc->history[i];
    candidate[npc->history_count] = event;
    char next_state[HORUG_SEQUENCE_STATE_CAPACITY];
    char replay_trace[HORUG_SEQUENCE_TRACE_CAPACITY];
    bool accepted = horug_sequence_replay(world->machines[npc->archetype], candidate,
        npc->history_count + 1, next_state, sizeof(next_state),
        replay_trace, sizeof(replay_trace));
    if (!accepted) {
        if (!quiet) printf("REJECTED %s: no transition from %s; NPC unchanged.\n",
                           event, npc->state);
        return false;
    }

    char previous[sizeof(npc->state)];
    snprintf(previous, sizeof(previous), "%s", npc->state);
    snprintf(npc->history[npc->history_count], sizeof(npc->history[npc->history_count]),
             "%s", event);
    ++npc->history_count;
    snprintf(npc->state, sizeof(npc->state), "%s", next_state);
    append_trace(npc, previous, event, next_state);
    host_effect(world, npc, event);
    if (!quiet) {
        printf("HORUG %s (%s): %s --[%s]--> %s\n", npc->id,
               archetype_name(npc->archetype), previous, event, next_state);
        printf("Behaviour: %s.\n", movement_action(npc));
        printf("Dialogue: %s\n", dialogue(npc));
        if (npc->archetype == MERCHANT)
            printf("Player gold: %d; %s stock: %d.\n", world->player_gold,
                   npc->id, npc->stock);
        if (npc->archetype == QUEST_GIVER)
            printf("Quest flags: accepted=%s started=%s objective=%s reward=%s.\n",
                npc->quest_accepted ? "yes" : "no", npc->quest_started ? "yes" : "no",
                npc->objective_completed ? "done" : "pending",
                npc->reward_granted ? "granted" : "pending");
    }
    return true;
}

static bool reference_step(Archetype archetype, char state[64], const char *event)
{
    for (size_t i = 0; i < sizeof(reference_transitions) / sizeof(reference_transitions[0]); ++i) {
        const ReferenceTransition *transition = &reference_transitions[i];
        if (transition->archetype == archetype && strcmp(transition->from, state) == 0 &&
            strcmp(transition->event, event) == 0) {
            snprintf(state, 64, "%s", transition->to);
            return true;
        }
    }
    return false;
}

static bool reference_matches(const Npc *npc)
{
    char state[64];
    snprintf(state, sizeof(state), "%s", npc->archetype == QUEST_GIVER ? "AVAILABLE" : "IDLE");
    for (size_t i = 0; i < npc->history_count; ++i)
        if (!reference_step(npc->archetype, state, npc->history[i])) return false;
    return strcmp(state, npc->state) == 0;
}

static bool interact(World *world, const char *id, const char *action, bool quiet)
{
    Npc *npc = find_npc(world, id);
    if (!npc) {
        if (!quiet) printf("Unknown NPC: %s\n", id);
        return false;
    }
    if (npc->archetype == GUARD) {
        const char *event = NULL;
        if (strcmp(action, "approach") == 0) event = "PLAYER_APPROACHED";
        else if (strcmp(action, "patrol") == 0) event = "PATROL_SIGNAL";
        else if (strcmp(action, "threat") == 0) event = "THREAT_DETECTED";
        else if (strcmp(action, "confirm") == 0) event = "THREAT_CONFIRMED";
        else if (strcmp(action, "lose") == 0) event = "THREAT_LOST";
        else if (strcmp(action, "clear") == 0) event = "THREAT_CLEARED";
        else if (strcmp(action, "leave") == 0) event = "PLAYER_LEFT";
        else if (strcmp(action, "patrol-reached") == 0) event = "PATROL_REACHED";
        if (event) return npc_event(world, npc, event, quiet);
    }
    if (npc->archetype == MERCHANT) {
        if (strcmp(action, "approach") == 0)
            return npc_event(world, npc, "PLAYER_APPROACHED", quiet);
        if (strcmp(action, "leave") == 0)
            return npc_event(world, npc, "PLAYER_LEFT", quiet);
        if (strcmp(action, "trade") == 0) {
            if (!npc_event(world, npc, "TRADE_REQUESTED", quiet)) return false;
            if (npc->stock > 0 && world->player_gold >= world->merchant_price) {
                npc->refusal_reason[0] = '\0';
                return npc_event(world, npc, "PURCHASE_SUCCESS", quiet);
            }
            snprintf(npc->refusal_reason, sizeof(npc->refusal_reason), "%s",
                     npc->stock == 0 ? "out of stock" : "insufficient gold");
            return npc_event(world, npc, "INSUFFICIENT_FUNDS", quiet);
        }
    }
    if (npc->archetype == QUEST_GIVER) {
        if (strcmp(action, "approach") == 0)
            return npc_event(world, npc, "PLAYER_APPROACHED", quiet);
        if (strcmp(action, "leave") == 0)
            return npc_event(world, npc, "PLAYER_LEFT", quiet);
        if (strcmp(action, "accept") == 0)
            return npc_event(world, npc, "QUEST_ACCEPTED", quiet);
        if (strcmp(action, "start") == 0) {
            if (!npc->quest_accepted) {
                if (!quiet) puts("Quest action rejected: accept the offered quest first.");
                return false;
            }
            return npc_event(world, npc, "QUEST_STARTED", quiet);
        }
        if (strcmp(action, "complete") == 0) {
            if (!npc->quest_started) {
                if (!quiet) puts("Quest action rejected: the quest is not in progress.");
                return false;
            }
            return npc_event(world, npc, "OBJECTIVE_COMPLETED", quiet);
        }
        if (strcmp(action, "reward") == 0) {
            if (!npc->objective_completed) {
                if (!quiet) puts("Quest action rejected: complete the objective first.");
                return false;
            }
            return npc_event(world, npc, "REWARD_GRANTED", quiet);
        }
    }
    if (!quiet) printf("Unsupported action '%s' for %s.\n", action, id);
    return false;
}

static void npc_restart(Npc *npc)
{
    const char *initial = npc->archetype == QUEST_GIVER ? "AVAILABLE" : "IDLE";
    npc->history_count = 0;
    npc->trace_used = 0;
    npc->quest_accepted = false;
    npc->quest_started = false;
    npc->objective_completed = false;
    npc->reward_granted = false;
    npc->refusal_reason[0] = '\0';
    snprintf(npc->state, sizeof(npc->state), "%s", initial);
    snprintf(npc->trace, sizeof(npc->trace), "%s (initial state)\n", initial);
    npc->trace_used = strlen(npc->trace);
}

static bool run_scenario(World *world, bool quiet)
{
    bool okay = true;
    okay &= interact(world, "guard-1", "approach", quiet);
    okay &= interact(world, "guard-1", "threat", quiet);
    okay &= interact(world, "guard-1", "confirm", quiet);
    okay &= interact(world, "guard-1", "lose", quiet);
    okay &= interact(world, "guard-1", "clear", quiet);
    okay &= interact(world, "guard-1", "patrol-reached", quiet);
    okay &= interact(world, "merchant-1", "approach", quiet);
    okay &= interact(world, "merchant-1", "trade", quiet);
    okay &= interact(world, "merchant-empty", "approach", quiet);
    okay &= interact(world, "merchant-empty", "trade", quiet);
    okay &= interact(world, "quest-1", "approach", quiet);
    okay &= interact(world, "quest-1", "accept", quiet);
    okay &= interact(world, "quest-1", "start", quiet);
    okay &= interact(world, "quest-1", "complete", quiet);
    okay &= interact(world, "quest-1", "reward", quiet);
    return okay;
}

static bool worlds_equal(const World *a, const World *b)
{
    if (a->player_gold != b->player_gold || a->npc_count != b->npc_count) return false;
    for (size_t i = 0; i < a->npc_count; ++i) {
        const Npc *x = &a->npcs[i], *y = &b->npcs[i];
        if (strcmp(x->id, y->id) || strcmp(x->state, y->state) ||
            x->history_count != y->history_count || strcmp(x->trace, y->trace) ||
            strcmp(x->refusal_reason, y->refusal_reason) ||
            x->stock != y->stock || x->quest_accepted != y->quest_accepted ||
            x->quest_started != y->quest_started ||
            x->objective_completed != y->objective_completed ||
            x->reward_granted != y->reward_granted) return false;
    }
    return true;
}

static int self_test(World *world)
{
    bool scenario_ok = run_scenario(world, true);
    bool isolation_ok = strcmp(find_npc(world, "guard-2")->state, "IDLE") == 0 &&
        strcmp(find_npc(world, "guard-1")->state, "PATROL") == 0;
    bool branches_ok = strcmp(find_npc(world, "merchant-1")->state, "FAREWELL") == 0 &&
        strcmp(find_npc(world, "merchant-empty")->state, "REFUSE") == 0;
    bool quest_ok = find_npc(world, "quest-1")->reward_granted &&
        strcmp(find_npc(world, "quest-1")->state, "REWARD_GRANTED") == 0;
    Npc *guard_two = find_npc(world, "guard-2");
    bool invalid_ok = !interact(world, "guard-2", "threat", true) &&
        guard_two->history_count == 0 && strcmp(guard_two->state, "IDLE") == 0;
    Npc *quest_npc = find_npc(world, "quest-1");
    size_t quest_history_before = quest_npc->history_count;
    bool invalid_quest_ok = !interact(world, "quest-1", "start", true) &&
        quest_npc->history_count == quest_history_before &&
        strcmp(quest_npc->state, "REWARD_GRANTED") == 0;
    bool c_matches = true;
    for (size_t i = 0; i < world->npc_count; ++i)
        c_matches &= reference_matches(&world->npcs[i]);
    printf("%s all three archetype scenarios complete\n", scenario_ok ? "PASS" : "FAIL");
    printf("%s shared guard machine keeps per-instance state independent\n", isolation_ok ? "PASS" : "FAIL");
    printf("%s funded purchase and out-of-stock refusal branch correctly\n", branches_ok ? "PASS" : "FAIL");
    printf("%s quest state, objective, and reward remain synchronized\n", quest_ok ? "PASS" : "FAIL");
    printf("%s invalid NPC interaction leaves that instance unchanged\n", invalid_ok ? "PASS" : "FAIL");
    printf("%s invalid quest state transition is rejected without history change\n",
           invalid_quest_ok ? "PASS" : "FAIL");
    printf("%s HORUG agrees with hand-coded reference transitions\n", c_matches ? "PASS" : "FAIL");
    return scenario_ok && isolation_ok && branches_ok && quest_ok && invalid_ok &&
           invalid_quest_ok && c_matches ? 0 : 1;
}

static int determinism_test(void)
{
    World first, second;
    if (!world_init(&first) || !world_init(&second)) return 2;
    bool a = run_scenario(&first, true);
    bool b = run_scenario(&second, true);
    bool same = a && b && worlds_equal(&first, &second);
    puts(same ? "PASS repeated NPC scenarios produce identical state and traces"
              : "FAIL repeated NPC scenarios differ");
    world_destroy(&first);
    world_destroy(&second);
    return same ? 0 : 1;
}

static void print_world(const World *world)
{
    printf("Player gold: %d\n", world->player_gold);
    for (size_t i = 0; i < world->npc_count; ++i) {
        const Npc *npc = &world->npcs[i];
        printf("%-16s %-12s state=%-16s events=%zu\n", npc->id,
               archetype_name(npc->archetype), npc->state, npc->history_count);
    }
}

static int demo(World *world)
{
    puts("Terminal game-world demo (no graphics engine or LLM required).\n");
    bool okay = run_scenario(world, false);
    puts("\nNPC instance status:");
    print_world(world);
    puts("\nGuard-1 execution trace:");
    fputs(find_npc(world, "guard-1")->trace, stdout);
    puts("\nThis NPC world is a deterministic simulation.");
    return okay ? 0 : 1;
}

static int interactive(World *world)
{
    puts("NPC world ready. Commands: LIST, STATUS, INTERACT <id> <action>, RESTART <id>, QUIT");
    puts("Actions: guard approach/patrol/threat/confirm/lose/clear/leave/patrol-reached; merchant approach/trade/leave; quest approach/accept/start/complete/reward/leave.");
    char line[160], id[32], action[40];
    for (;;) {
        printf("npc-world> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, "QUIT") == 0) break;
        if (strcmp(line, "LIST") == 0 || strcmp(line, "STATUS") == 0) {
            print_world(world);
        } else if (sscanf(line, "RESTART %31s", id) == 1) {
            Npc *npc = find_npc(world, id);
            if (npc) { npc_restart(npc); printf("%s restarted at %s; other NPCs are unchanged.\n", id, npc->state); }
            else printf("Unknown NPC: %s\n", id);
        } else if (sscanf(line, "INTERACT %31s %39s", id, action) == 2) {
            (void)interact(world, id, action, false);
        } else if (line[0] != '\0') {
            puts("Unknown command.");
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    enum { DEMO, INTERACTIVE, SELF_TEST, DETERMINISM } mode = DEMO;
    if (argc == 2 && strcmp(argv[1], "--interactive") == 0) mode = INTERACTIVE;
    else if (argc == 2 && strcmp(argv[1], "--self-test") == 0) mode = SELF_TEST;
    else if (argc == 2 && strcmp(argv[1], "--determinism-test") == 0) mode = DETERMINISM;
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--interactive|--self-test|--determinism-test]\n", argv[0]);
        return 2;
    }

    if (mode == DETERMINISM) return determinism_test();
    World world;
    if (!world_init(&world)) {
        fprintf(stderr, "Could not load all NPC HORUG definitions.\n");
        world_destroy(&world);
        return 2;
    }
    int result = mode == INTERACTIVE ? interactive(&world)
        : mode == SELF_TEST ? self_test(&world) : demo(&world);
    world_destroy(&world);
    return result;
}
