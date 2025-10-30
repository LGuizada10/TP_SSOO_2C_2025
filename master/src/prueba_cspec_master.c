// ================================================================
// Test del módulo Master (UTN FRBA - Sistemas Operativos)
// ================================================================

// 💥 Parche: evita conflicto entre commons/string.h y readline.h
#define _READLINE_READLINE_H
#define _READLINE_HISTORY_H
#define _READLINE_H_

#include <cspecs/cspec.h>
#include "master.h"

int fake_socket_qc = 1;
int fake_socket_w1 = 2;

context (MASTER_MODULE) {

    describe("Estructuras básicas") {
        it("crea queries y workers correctamente") {
            inicializar_master("tests/config_master_test.cfg");

            t_worker* w = crear_estructura_worker(1, fake_socket_w1);
            should_bool(w->libre);

            t_query* q = crear_estructura_query("/tmp/q.sql", 2, fake_socket_qc);
            should_int(q->id);
            should_int(q->prioridad);
        } end
    }

    describe("Planificador FIFO") {
        it("envía query a worker libre") {
            ALGORITMO_PLANIFICACION = "FIFO";

            t_query* q = crear_estructura_query("/tmp/q2.sql", 2, fake_socket_qc);
            push_ready(q);
            sem_post(&sem_worker_disponible);

            pthread_t th;
            pthread_create(&th, NULL, (void*)planificador_corto_plazo, NULL);
            sleep(1);
            finalizar_master = true;
            pthread_cancel(th);

            should_int(queue_size(cola_exec));
        } end
    }

} end_context
