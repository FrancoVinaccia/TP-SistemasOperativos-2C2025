#include "include/gestor.h"

// ENVIO DE PAQUETES

void enviar_query_worker(int socket, t_query* query) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(QUERY);

    uint32_t path_len = strlen(query->path) + 1; // +1 por '\0'

    paquete->buffer->size = sizeof(uint32_t)   // qid
                          + sizeof(int)        // pc
                          + sizeof(uint32_t)   // longitud del path
                          + path_len;          // path

    paquete->buffer->stream = malloc(paquete->buffer->size);
    int desplazamiento = 0;

    memcpy(paquete->buffer->stream + desplazamiento, &query->qid, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);

    memcpy(paquete->buffer->stream + desplazamiento, &path_len, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    
    memcpy(paquete->buffer->stream + desplazamiento, query->path, path_len);
    desplazamiento += path_len;
    
    memcpy(paquete->buffer->stream + desplazamiento, &query->pc, sizeof(int));
    desplazamiento += sizeof(int);

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar el proceso al worker");
    }
    eliminar_paquete(paquete);
}

//estado = 1 exito, = 0 error
void enviar_finalizacion_query(int socket, int estado) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(FIN_QUERY);

    paquete->buffer->size = sizeof(int);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &estado, sizeof(int));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar finalización de query al qc");
    }

    eliminar_paquete(paquete);
}

// ====== Envio LECTURA (sin qid) al QC, estilo enviar_query_worker ======

void enviar_lectura_qc(int socket, t_lectura* lectura) {
    if (!lectura) {
        log_error(LOGGER_MASTER, "enviar_lectura_qc: lectura NULL");
        return;
    }

    // Normalizar NULLs a cadenas vacías con '\0'
    const char* file = lectura->file ? lectura->file : "";
    const char* tag  = lectura->tag  ? lectura->tag  : "";
    const char* cont = lectura->contenido ? lectura->contenido : "";

    // +1 por el '\0' (mismo criterio que tu enviar_query_worker con path)
    uint32_t len_file = (uint32_t)(strlen(file) + 1);
    uint32_t len_tag  = (uint32_t)(strlen(tag)  + 1);
    uint32_t len_cont = (uint32_t)(strlen(cont) + 1);

    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(LECTURA);

    paquete->buffer->size = sizeof(uint32_t) + len_file   // len_file + file
                          + sizeof(uint32_t) + len_tag    // len_tag  + tag
                          + sizeof(uint32_t) + len_cont;  // len_cont + contenido

    paquete->buffer->stream = malloc(paquete->buffer->size);
    if (!paquete->buffer->stream) {
        log_error(LOGGER_MASTER, "enviar_lectura_qc: malloc fallo (size=%u)", paquete->buffer->size);
        eliminar_paquete(paquete);
        return;
    }

    int desplazamiento = 0;

    // len_file
    memcpy(paquete->buffer->stream + desplazamiento, &len_file, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    // file
    memcpy(paquete->buffer->stream + desplazamiento, file, len_file);
    desplazamiento += (int)len_file;

    // len_tag
    memcpy(paquete->buffer->stream + desplazamiento, &len_tag, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    // tag
    memcpy(paquete->buffer->stream + desplazamiento, tag, len_tag);
    desplazamiento += (int)len_tag;

    // len_contenido
    memcpy(paquete->buffer->stream + desplazamiento, &len_cont, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    // contenido
    memcpy(paquete->buffer->stream + desplazamiento, cont, len_cont);
    desplazamiento += (int)len_cont;

    // Enviar y limpiar (mismo patrón que enviar_query_worker)
    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar LECTURA al QC");
    } else {
        log_info(LOGGER_MASTER, "LECTURA enviada al QC (sin qid en payload)");
    }
    eliminar_paquete(paquete);
}

void enviar_interrupcion(int socket, uint32_t qid) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(INTERRUPCION);
    paquete->buffer->size = sizeof(uint32_t);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &qid, sizeof(uint32_t));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar la interrupcion al worker");
    }
    log_info(LOGGER_MASTER, MAGENTA "Interrupcion enviada al worker");

    eliminar_paquete(paquete);
}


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

t_query_desalojada* recibir_query_desalojada(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_query_desalojada* handshake = deserializar_query_desalojada(paquete->buffer);
    eliminar_paquete(paquete);
    return handshake;
}

t_query_desalojada* deserializar_query_desalojada(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_query_desalojada* query = malloc(sizeof(t_query_desalojada));

    memcpy(&query->qid, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    memcpy(&query->pc, stream + offset, sizeof(int));

    return query;
}

t_lectura* recibir_lectura(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_lectura* lec = deserializar_lectura(paquete->buffer);
    eliminar_paquete(paquete);
    return lec;
}

t_lectura* deserializar_lectura(t_buffer* buffer) {
    t_lectura* lec = malloc(sizeof(t_lectura));
    void* stream = buffer->stream;
    int offset = 0;

    // qid
    memcpy(&lec->qid, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // file
    uint32_t len_file = 0;
    memcpy(&len_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lec->file = malloc(len_file);
    memcpy(lec->file, stream + offset, len_file);
    offset += len_file;

    // tag
    uint32_t len_tag = 0;
    memcpy(&len_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lec->tag = malloc(len_tag);
    memcpy(lec->tag, stream + offset, len_tag);
    offset += len_tag;

    // contenido
    uint32_t len_contenido = 0;
    memcpy(&len_contenido, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    lec->contenido = malloc(len_contenido);
    memcpy(lec->contenido, stream + offset, len_contenido);
    offset += len_contenido;

    return lec;
}