#include "ListaLecturas.h"
#include <new>

/**
 * @brief Inicializa la lista enlazada vacía con su capacidad máxima.
 */
ListaLecturas::ListaLecturas(uint8_t capacidadMaxima)
    : _cabeza(nullptr),
      _cola(nullptr),
      _cantidad(0),
      _capacidadMaxima(capacidadMaxima > 0 ? capacidadMaxima : 1) {
}

/**
 * @brief Libera toda la memoria dinámica al destruir el objeto.
 */
ListaLecturas::~ListaLecturas() {
    limpiar();
}

/**
 * @brief Agrega un nodo al final de la lista y descarta el primero si excede el máximo.
 */
void ListaLecturas::agregar(const LecturaAmbiental& lectura) {
    NodoLectura* nuevo = new (std::nothrow) NodoLectura;
    if (nuevo == nullptr) {
        return;
    }
    nuevo->dato = lectura;
    nuevo->siguiente = nullptr;

    if (_cola == nullptr) {
        _cabeza = nuevo;
        _cola = nuevo;
    } else {
        _cola->siguiente = nuevo;
        _cola = nuevo;
    }
    _cantidad++;

    while (_cantidad > _capacidadMaxima && _cabeza != nullptr) {
        NodoLectura* antiguo = _cabeza;
        _cabeza = _cabeza->siguiente;
        if (_cabeza == nullptr) {
            _cola = nullptr;
        }
        delete antiguo;
        _cantidad--;
    }
}

/**
 * @brief Recorre la lista liberando cada nodo uno por uno.
 */
void ListaLecturas::limpiar() {
    NodoLectura* actual = _cabeza;
    while (actual != nullptr) {
        NodoLectura* siguiente = actual->siguiente;
        delete actual;
        actual = siguiente;
    }
    _cabeza = nullptr;
    _cola = nullptr;
    _cantidad = 0;
}

/**
 * @brief Retorna la cantidad de nodos actualmente enlazados.
 */
uint8_t ListaLecturas::cantidad() const {
    return _cantidad;
}

/**
 * @brief Retorna true si no existen nodos en la lista.
 */
bool ListaLecturas::estaVacia() const {
    return _cantidad == 0;
}

/**
 * @brief Permite iterar la lista desde el nodo más antiguo al más reciente.
 */
const NodoLectura* ListaLecturas::obtenerCabeza() const {
    return _cabeza;
}

/**
 * @brief Retorna la medición más reciente almacenada en el nodo cola.
 */
const LecturaAmbiental* ListaLecturas::obtenerUltima() const {
    if (_cola == nullptr) {
        return nullptr;
    }
    return &_cola->dato;
}
