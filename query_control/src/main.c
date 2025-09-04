#include <utils/hello.h>


#include "connection.h"

int main(int argc, char* argv[]) {
    saludar("query_control");
    const char* config_path = "../query_control.cfg";
    if (conectar_a_master(config_path)) {
        printf("Conexión exitosa con Master\n");
        // Bucle de espera para futuras funcionalidades
        while(1) {
            // Agregar logica posteriormente
            sleep(1);
        }
    } else {
        printf("Error al conectar con Master\n");
        return 1;
    }
    return 0;
}
