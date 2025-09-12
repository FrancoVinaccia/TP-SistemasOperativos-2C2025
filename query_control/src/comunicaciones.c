#include "include/gestor.h"

// ENVIO DE PAQUETES
void enviar_handshake_query(int socket) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(HANDSHAKE_QUERY);
    uint32_t tam_query = strlen(query) + 1;

    paquete->buffer->size = tam_query + sizeof(int) + sizeof(uint32_t);
    paquete->buffer->stream = malloc(paquete->buffer->size);
    int offset = 0;

    memcpy(paquete->buffer->stream + offset, &tam_query, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, query, tam_query);
    offset += tam_query;
    memcpy(paquete->buffer->stream + offset, &prioridad, sizeof(int));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_QUERY, "Error al enviar el Handshake a Master");
    }
    eliminar_paquete(paquete);
}

// RECIBO DE PAQUETES