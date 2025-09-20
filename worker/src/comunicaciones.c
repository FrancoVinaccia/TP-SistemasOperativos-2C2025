#include "include/gestor.h"

// ENVIO DE PAQUETES
void enviar_file_tag_storage(char* file, char* tag, op_code codigo) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(codigo);
    uint32_t tam_file = strlen(file) + 1;
    uint32_t tam_tag = strlen(tag) + 1;

    paquete->buffer->size = sizeof(uint32_t) * 2 + tam_file + tam_tag;
    paquete->buffer->stream = malloc(paquete->buffer->size);
    int offset = 0;

    memcpy(paquete->buffer->stream + offset, &tam_file, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, file, tam_file);
    offset += tam_file;

    memcpy(paquete->buffer->stream + offset, &tam_tag, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, tag, tam_tag);
    offset += tam_tag;

    if (enviar_paquete(paquete, socket_storage) == -1) {
        log_error(LOGGER_WORKER, "Error al enviar el file_tag a Storage");
    }
    eliminar_paquete(paquete);
}

void enviar_truncate(char* file, char* tag, int tam) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(INST_TRUNCATE);
    uint32_t tam_file = strlen(file) + 1;
    uint32_t tam_tag = strlen(tag) + 1;

    paquete->buffer->size = sizeof(uint32_t) * 2 + sizeof(int) + tam_file + tam_tag;
    paquete->buffer->stream = malloc(paquete->buffer->size);
    int offset = 0;

    memcpy(paquete->buffer->stream + offset, &tam_file, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, file, tam_file);
    offset += tam_file;

    memcpy(paquete->buffer->stream + offset, &tam_tag, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, tag, tam_tag);
    offset += tam_tag;

    memcpy(paquete->buffer->stream + offset, &tam, sizeof(int));
    offset += sizeof(int);

    if (enviar_paquete(paquete, socket_storage) == -1) {
        log_error(LOGGER_WORKER, "Error al enviar TRUNCATE a Storage");
    }
    eliminar_paquete(paquete);
}

void enviar_tag(char* file, char* tag, char* param1) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(INST_TAG);
    uint32_t tam_file = strlen(file) + 1;
    uint32_t tam_tag = strlen(tag) + 1;
    uint32_t tam_param1 = strlen(param1) + 1;

    paquete->buffer->size = sizeof(uint32_t) * 3 + tam_file + tam_tag + tam_param1;
    paquete->buffer->stream = malloc(paquete->buffer->size);
    int offset = 0;

    memcpy(paquete->buffer->stream + offset, &tam_file, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, file, tam_file);
    offset += tam_file;

    memcpy(paquete->buffer->stream + offset, &tam_tag, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, tag, tam_tag);
    offset += tam_tag;

    memcpy(paquete->buffer->stream + offset, &tam_param1, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + offset, param1, tam_param1);
    offset += tam_param1;

    if (enviar_paquete(paquete, socket_storage) == -1) {
        log_error(LOGGER_WORKER, "Error al enviar el tag a Storage");
    }
    eliminar_paquete(paquete);
}

void enviar_fin_query(int socket, uint32_t id) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(FIN_QUERY);
    paquete->buffer->size = sizeof(uint32_t);
    paquete->buffer->stream = malloc(paquete->buffer->size);
    memcpy(paquete->buffer->stream, &id, sizeof(uint32_t));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_WORKER, "Error al enviar FIN_QUERY a Master");
    }
    eliminar_paquete(paquete);
}

// RECIBO DE PAQUETES
t_query* recibir_query(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_query* query = deserializar_query(paquete->buffer);
    eliminar_paquete(paquete);
    return query;
}

t_query* deserializar_query(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_query* query = malloc(sizeof(t_query));

    memcpy(&query->id, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tam_path;
    memcpy(&tam_path, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->path = malloc(tam_path);
    memcpy(query->path, stream + offset, tam_path);
    offset += tam_path;

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->file = malloc(tam_file);
    memcpy(query->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->tag = malloc(tam_tag);
    memcpy(query->tag, stream + offset, tam_tag);
    offset += tam_tag;

    memcpy(&query->pc, stream + offset, sizeof(int));
    offset += sizeof(int);

    return query;
}