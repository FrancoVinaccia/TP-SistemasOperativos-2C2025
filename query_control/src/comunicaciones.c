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
t_lectura* recibir_lectura(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_lectura* lectura = deserializar_lectura(paquete->buffer);
    eliminar_paquete(paquete);
    return lectura;
}

t_lectura* deserializar_lectura(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_lectura* lectura = malloc(sizeof(t_lectura));

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lectura->file = malloc(tam_file);
    memcpy(lectura->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lectura->tag = malloc(tam_tag);
    memcpy(lectura->tag, stream + offset, tam_tag);
    offset += tam_tag;

    uint32_t tam_contenido;
    memcpy(&tam_contenido, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lectura->contenido = malloc(tam_contenido);
    memcpy(lectura->contenido, stream + offset, tam_contenido);

    return lectura;
}