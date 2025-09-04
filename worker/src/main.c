#include <utils/hello.h>


#include "connection.h"

int main(int argc, char* argv[]) {
    saludar("worker");
    const char* config_path = "../worker.cfg";
    if (conectar_a_storage_y_master(config_path)) {
        printf("Conexión exitosa con Storage y Master\n");
        // Bucle de espera para futuras funcionalidades
        while(1) {
            // Agregar logica posteriormente
            sleep(1);
        }
    } else {
        printf("Error al conectar con Storage o Master\n");
        return 1;
    }
    return 0;
}
