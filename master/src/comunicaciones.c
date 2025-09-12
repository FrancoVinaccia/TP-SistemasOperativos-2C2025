#include "include/gestor.h"

// ENVIO DE PAQUETES

// RECIBO DE PAQUETES
t_handshake_query* recibir_handshake_query(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_handshake_query* handshake = deserializar_handshake_query(paquete->buffer);
    eliminar_paquete(paquete);
    return handshake;
}

t_handshake_query* deserializar_handshake_query(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_handshake_query* handshake = malloc(sizeof(t_handshake_query));

    uint32_t tam_query;
    memcpy(&tam_query, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    handshake->query = malloc(tam_query);
    memcpy(handshake->query, stream + offset, tam_query);
    offset += tam_query;

    memcpy(&handshake->prioridad, stream + offset, sizeof(int));

    return handshake;
}