#ifndef LISTA_LECTURAS_H
#define LISTA_LECTURAS_H

#include "CavaTypes.h"

/**
 * @brief Lista enlazada simple acotada para almacenar lecturas ambientales en RAM.
 *
 * Mantiene hasta _capacidadMaxima nodos ordenados cronológicamente (FIFO).
 * Cuando se supera el límite, libera automáticamente el nodo más antiguo.
 */
class ListaLecturas {
public:
    /**
     * @brief Constructor de la lista enlazada de lecturas.
     * @param capacidadMaxima Cantidad máxima de nodos retenidos simultáneamente en RAM.
     */
    explicit ListaLecturas(uint8_t capacidadMaxima = MAX_HISTORIAL_RAM);

    /**
     * @brief Destructor que libera todos los nodos dinámicos de la lista.
     */
    ~ListaLecturas();

    /**
     * @brief Inserta una nueva lectura al final de la lista enlazada.
     * @param lectura Estructura con la medición ambiental a almacenar.
     */
    void agregar(const LecturaAmbiental& lectura);

    /**
     * @brief Libera todos los nodos de la lista dejándola vacía.
     */
    void limpiar();

    /**
     * @brief Devuelve la cantidad actual de nodos en la lista.
     * @return Número de lecturas almacenadas.
     */
    uint8_t cantidad() const;

    /**
     * @brief Indica si la lista no contiene elementos.
     * @return true si la lista está vacía.
     */
    bool estaVacia() const;

    /**
     * @brief Devuelve el puntero al primer nodo para recorrer la lista.
     * @return Puntero constante al nodo cabeza o nullptr si está vacía.
     */
    const NodoLectura* obtenerCabeza() const;

    /**
     * @brief Devuelve la lectura almacenada en el último nodo de la lista.
     * @return Puntero constante a la última lectura o nullptr si está vacía.
     */
    const LecturaAmbiental* obtenerUltima() const;

private:
    NodoLectura* _cabeza;
    NodoLectura* _cola;
    uint8_t _cantidad;
    uint8_t _capacidadMaxima;

    // Evitar copias superficiales que puedan duplicar punteros dinámicos.
    ListaLecturas(const ListaLecturas&);
    ListaLecturas& operator=(const ListaLecturas&);
};

#endif // LISTA_LECTURAS_H
