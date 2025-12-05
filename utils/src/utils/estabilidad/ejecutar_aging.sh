#!/bin/bash

# 1. Nos movemos a la carpeta del binario (Ajusta la ruta si es necesario)
cd /home/utnso/so-deploy/tp-2025-2c-SrtHaters/query_control/bin/

# Verificación de seguridad
if [ ! -f "./query_control" ]; then
    echo "ERROR: No encuentro 'query_control' en $(pwd)"
    exit 1
fi

echo "Iniciando prueba de carga masiva: 4 Agings x 25 Instancias..."

# Bucle externo: Itera por los 4 tipos de Aging (AGING_1, AGING_2, AGING_3, AGING_4)
for q in {1..4}
do
    echo "--> Lanzando lote de AGING_$q..."
    
    # Bucle interno: Lanza las 25 copias de ese Aging
    for i in {1..25}
    do
        # Nombramos el log incluyendo el número de Aging y el número de instancia
        # Ejemplo: aging1_log_5.log
        LOG_FILE="../aging${q}_log_${i}.log"
        
        # Ejecutamos: ./query_control [NOMBRE_QUERY] [PRIORIDAD]
        nohup ./query_control "AGING_$q" 20 > "$LOG_FILE" 2>&1 &
        
        # Pequeño delay para no saturar el puerto del Master instantáneamente
        sleep 0.1
    done
    
    # Opcional: Un segundo de respiro entre lotes de distintos Agings
    sleep 1
done

echo "¡Misión cumplida! Se lanzaron las 100 instancias en segundo plano."
