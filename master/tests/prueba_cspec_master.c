#include "../src/master.h"
#include <cspecs/cspec.h> // ⚠️ debe ir siempre al final de los includes

// -----------------------------------------------------------------------------
// Tests de integración del módulo MASTER
// -----------------------------------------------------------------------------

context (test_master_integracion) {

    describe("Creación de estructuras básicas") {

        it("crea correctamente un worker libre") {
            // --- Arrange ---
            int fake_socket_w = 42;

            // --- Act ---
            t_worker* w = crear_estructura_worker(1, fake_socket_w);

            // --- Assert ---
            should_ptr(w) not be null;
            should_int(w->id) be equal to(1);
            should_int(w->socket_worker) be equal to(42);
            should_bool(w->libre) be equal to(true);

            // --- Cleanup ---
            free(w);
        } end


        it("crea correctamente una query en estado READY") {
            // --- Arrange ---
            int fake_socket_qc = 99;
            char* path = "/tmp/query1.sql";

            // --- Act ---
            t_query* q = crear_estructura_query(path, 5, fake_socket_qc);

            // --- Assert ---
            should_ptr(q) not be null;
            should_string(q->path) be equal to(path);
            should_int(q->prioridad) be equal to(5);
            should_int(q->socket_qc) be equal to(99);
            should_int(q->estado) be equal to(READY);

            // --- Cleanup ---
            free(q);
        } end

    } end


    describe("Gestión de colas del planificador") {

        it("inserta correctamente una query en la cola READY") {
            // --- Arrange ---
            cola_ready = queue_create();
            sem_init(&sem_query_ready, 0, 0);
            pthread_mutex_init(&mutex_cola_ready, NULL);

            t_query* q = crear_estructura_query("/tmp/q2.sql", 3, 88);

            // --- Act ---
            pthread_mutex_lock(&mutex_cola_ready);
            queue_push(cola_ready, q);
            pthread_mutex_unlock(&mutex_cola_ready);

            // --- Assert ---
            should_int(queue_size(cola_ready)) be equal to(1);
            t_query* q_peek = queue_peek(cola_ready);
            should_string(q_peek->path) be equal to("/tmp/q2.sql");

            // --- Cleanup ---
            queue_destroy_and_destroy_elements(cola_ready, free);
            sem_destroy(&sem_query_ready);
            pthread_mutex_destroy(&mutex_cola_ready);
        } end


        it("permite mover una query de READY a EXEC correctamente") {
            // --- Arrange ---
            cola_ready = queue_create();
            cola_exec  = queue_create();

            t_query* q = crear_estructura_query("/tmp/q3.sql", 2, 77);
            queue_push(cola_ready, q);

            // --- Act ---
            pthread_mutex_init(&mutex_cola_ready, NULL);
            pthread_mutex_init(&mutex_cola_exec, NULL);

            pthread_mutex_lock(&mutex_cola_ready);
            t_query* q_exec = queue_pop(cola_ready);
            pthread_mutex_unlock(&mutex_cola_ready);

            q_exec->estado = EXEC;

            pthread_mutex_lock(&mutex_cola_exec);
            queue_push(cola_exec, q_exec);
            pthread_mutex_unlock(&mutex_cola_exec);

            // --- Assert ---
            should_int(queue_size(cola_ready)) be equal to(0);
            should_int(queue_size(cola_exec)) be equal to(1);

            t_query* q_test = queue_peek(cola_exec);
            should_int(q_test->estado) be equal to(EXEC);

            // --- Cleanup ---
            queue_destroy_and_destroy_elements(cola_ready, free);
            queue_destroy_and_destroy_elements(cola_exec, free);
            pthread_mutex_destroy(&mutex_cola_ready);
            pthread_mutex_destroy(&mutex_cola_exec);
        } end

    } end


    describe("Asignación de worker y query") {

        it("marca correctamente un worker como ocupado") {
            // --- Arrange ---
            t_worker* w = crear_estructura_worker(2, 50);
            t_query* q = crear_estructura_query("/tmp/q4.sql", 1, 33);

            // --- Act ---
            w->libre = false;
            w->id_query = q->id;
            q->estado = EXEC;

            // --- Assert ---
            should_bool(w->libre) be equal to(false);
            should_int(w->id_query) be equal to(q->id);
            should_int(q->estado) be equal to(EXEC);

            // --- Cleanup ---
            free(w);
            free(q);
        } end

    } end

}
