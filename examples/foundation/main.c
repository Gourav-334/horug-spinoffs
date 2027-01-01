#include "horug_app.h"

#include <stdio.h>

static void print_json_string(const char *value)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)value; *p != '\0'; ++p) {
        switch (*p) {
            case '"': fputs("\\\"", stdout); break;
            case '\\': fputs("\\\\", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:
                if (*p < 0x20) printf("\\u%04x", *p);
                else putchar(*p);
        }
    }
    putchar('"');
}

int main(int argc, char **argv)
{
    const char *definition = argc > 1
        ? argv[1]
        : "examples/foundation/controller.eflam";
    const char *symbol = argc > 2 ? argv[2] : "GO";
    const char *paths[] = {definition};
    const char *symbols[] = {symbol};
    char error[256] = {0};
    horug_app_machine machine;
    horug_app_result result;
    horug_app_machine_init(&machine);
    horug_app_result_init(&result);

    if (!horug_app_machine_load(&machine, paths, 1, error, sizeof(error))) {
        fprintf(stderr, "HORUG load failed: %s\n", error);
        return 2;
    }
    if (!horug_app_execute(&machine, symbols, 1, &result, error, sizeof(error))) {
        fprintf(stderr, "HORUG execution failed: %s\n", error);
        horug_app_machine_destroy(&machine);
        return 3;
    }

    /* Host action dispatch is separate from HORUG execution. */
    const char *action = result.accepted ? "controller_event_accepted" : "no_action";
    printf("{\"accepted\":%s,\"state\":", result.accepted ? "true" : "false");
    print_json_string(result.final_state);
    printf(",\"action\":");
    print_json_string(action);
    printf(",\"trace\":[");
    const horug_log_node *node = result.trace.head;
    bool first = true;
    while (node != NULL) {
        if (!first) putchar(',');
        first = false;
        printf("{\"state\":");
        print_json_string(node->cur_state != NULL ? node->cur_state : "");
        if (node->sym != NULL) {
            printf(",\"symbol\":");
            print_json_string(node->sym);
        }
        if (node->trans_state != NULL) {
            printf(",\"next\":");
            print_json_string(node->trans_state);
        }
        putchar('}');
        node = node->next;
    }
    puts("]}");

    bool accepted = result.accepted;
    horug_app_result_destroy(&result);
    horug_app_machine_destroy(&machine);
    return accepted ? 0 : 1;
}
