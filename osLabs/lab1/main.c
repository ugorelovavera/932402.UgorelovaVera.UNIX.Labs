#include "roles.h"
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>

int main(void) {
    Monitor m;
    if (monitor_init(&m) != 0) { perror("monitor_init"); return 1; }

    ProducerArgs pa = { .m = &m, .count = 5 };
    ConsumerArgs ca = { .m = &m, .count = 5 };

    pthread_t pt, ct;
    bool pt_started = false, ct_started = false;
    bool pt_joined  = false, ct_joined  = false;
    int  rc = 0;

    if (producer_start(&pt, &pa) != 0) { perror("producer_start"); rc = 1; goto cleanup; }
    pt_started = true;
    if (consumer_start(&ct, &ca) != 0) { perror("consumer_start"); rc = 1; goto cleanup; }
    ct_started = true;

    /* Штатный путь */
    if (pthread_join(pt, NULL) == 0) pt_joined = true;
    monitor_stop(&m);                        // идемпотентно, будит всех
    if (pthread_join(ct, NULL) == 0) ct_joined = true;

cleanup:
    monitor_stop(&m);                        // идемпотентно: no-op, если уже стоп
    if (ct_started && !ct_joined) pthread_join(ct, NULL);
    if (pt_started && !pt_joined) pthread_join(pt, NULL);
    monitor_destroy(&m);
    return rc;
}
