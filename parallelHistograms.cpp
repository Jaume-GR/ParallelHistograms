/**
* parallelHistograms.cpp
*
* Implementación paralela de una solución para el problema
* de los histogramas acumulativos usando oneTBB y escrita en C++
*/
#include <oneapi/tbb.h>
#include <iostream>
#include <vector>
#include <limits>

// docker run --rm -it -v "${PWD}:/project" mfisherman/onetbb

namespace parallelHistograms {
    // Se utilizan constexpr ya que los #define no se restringen solo al ámbito del namespace
    constexpr bool SPACING_PRINT = false;
    constexpr bool USE_INTERVAL_COUNTER_V2 = true;

    // Struct que conforma un intervalo
    struct Intervalo {
        double inf, sup;
        bool right_closed; // solo derecha ya que todos los intervalos están cerrados por la izquierda en la práctica
        bool pertenece(double a) {
            return (inf <= a && ((right_closed && a <= sup) || (!right_closed && a < sup)));
        }
    };

    /**
    Obtiene mediante una reducción en árbol [con parallel_reduce()] el máximo y el mínimo de un vector de doubles.
     @param  v Vector de entrada
     @return Struct con los valores min y máx
    */
    auto minmax_vector(std::vector<double>& v) { // El & toma el valor pasado por parámetro sin copiar inecesariamente el vector
        if(v.empty()) throw "Error: el vector de entrada está vacío.";
        struct duo {double min, max;};
        
        // intervalo de valores neutros (+inf, -inf) para encontrar máximo y mínimo
        // si ponemos +inf como valor mínimo, cualquier valor que entre lo sustituirá que es lo que nos interesa
        duo limits = {std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};

        duo res_minmax = oneapi::tbb::parallel_reduce(
            oneapi::tbb::blocked_range<int>(0, v.size()),
            limits,
            [&](const oneapi::tbb::blocked_range<int>& r, duo minmax_local) {
                for(int i = r.begin(); i < r.end(); i++) {
                    if(v[i] < minmax_local.min) minmax_local.min = v[i];
                    if(v[i] > minmax_local.max) minmax_local.max = v[i];
                }
                return minmax_local;
            },
            [](duo a, duo b){
                return duo{(a.min <= b.min ? a.min : b.min), (a.max >= b.max ? a.max : b.max)};
            }
        );
        return res_minmax;
    }

    /**
    Crea los intervalos
    Se ha decidido utilizar el índice interno de parallel for en lugar de un blocked_range
    ya que este no nos aporta ninguna ventaja adicional en este caso y además queda más limpio.
     @param minres Mínimo del vector
     @param maxres Máximo del vector
     @param intrv  Array de intervalos
     @param N_BINS Cantidad de intervalos
    */
    void interval_gen(double minres, double maxres, Intervalo intrv[], int N_BINS) {
        if(N_BINS <= 0) throw "Error al generar intervalos: valor de N_BINS no válido";
        double diff = maxres - minres;
        double quart = diff/N_BINS;
        oneapi::tbb::parallel_for(
            0, 
            N_BINS,
            [&](int i){
                double inf = minres + (i * quart);
                double sup = inf + quart;
                intrv[i] = {inf, sup, i == N_BINS-1};
            }
        );
    }

    /**
    Versión parallel_for()
    A partir de los intervalos definidos, comprueba y cuenta el número de elementos
    del vector que pertenecen a cada uno de los intervalos.
     @param  v        Vector de entrada
     @param  intrv    Array de intervalos
     @param  N_BINS   Cantidad de intervalos
     @return counter  Vector de 'N_BINS' enteros, cada uno con la cantidad de elementos
                    del intervalo en dicha posición
    n*m 
    */
    std::vector<int> interval_counters(std::vector<double>& v, Intervalo intrv[], int N_BINS) {
        if(N_BINS <= 0) throw "Error al generar contadores: valor de N_BINS no válido";
        std::vector<int> counter(N_BINS, 0);
        oneapi::tbb::parallel_for(
            0, 
            N_BINS,
            [&](int i){
                    for(int j = 0; j < v.size(); j++){
                        if(intrv[i].pertenece(v[j])) counter[i] += 1;
                    }
            }
        );
        return counter;
    }

    /**
    Versión parallel_reduce()
    A partir de los intervalos definidos, comprueba y cuenta el número de elementos
    del vector que pertenecen a cada uno de los intervalos.
     @param  v        Vector de entrada
     @param  intrv    Array de intervalos
     @param  N_BINS   Cantidad de intervalos
     @return counter  Vector de 'N_BINS' enteros, cada uno con la cantidad de elementos
                    del intervalo en dicha posición
    m*n
    */
    std::vector<int> interval_countersV2(std::vector<double>& v, Intervalo intrv[], int N_BINS) {
        if(N_BINS <= 0) throw "Error al generar contadores: valor de N_BINS no válido";
        std::vector<int> counter(N_BINS, 0);
        std::vector<int> elneutro(N_BINS, 0);

        counter = oneapi::tbb::parallel_reduce(
            oneapi::tbb::blocked_range<int>(0, v.size()),
            elneutro,
            [&](const oneapi::tbb::blocked_range<int>& r, std::vector<int> local_counter) {
                for(int i = r.begin(); i < r.end(); i++) {
                    for(int j = 0; j < N_BINS; j++) {
                        if(intrv[j].pertenece(v[i])) {
                            local_counter[j] += 1;
                            break;
                        }
                    }
                }
                return local_counter;
            },
            [&](std::vector<int> a, std::vector<int> b) {
                for(int i = 0; i < N_BINS; i++) a[i] += b[i];
                return a;
            }
        );
        return counter;
    }

    /**
    Obtiene a partir del vector de contadores el histograma acumulado.
     @param counter Vector de contadores
     @param N_BINS  Cantidad de contadores
     @return Vector de contadores acumulado 
    */
    std::vector<int> get_cumul_histogram(std::vector<int>& counter, int N_BINS) {
        if(N_BINS <= 0) throw "Error al generar histograma: valor de N_BINS no válido";
        std::vector<int> cumul_histogram(N_BINS, 0);

        oneapi::tbb::parallel_scan(
            oneapi::tbb::blocked_range<int>(0, N_BINS),
            0,
            [&](const oneapi::tbb::blocked_range<int>& r, int local_accumulator, bool is_final_scan) {
                for(int i = r.begin(); i < r.end(); i++) {
                    local_accumulator += counter[i];
                
                    if(is_final_scan) cumul_histogram[i] = local_accumulator;
                }
                return local_accumulator;
            },
            [](int a, int b) {
                return a + b;
            }
        );
        return cumul_histogram;
    }

    /**
    RUN (main function)
     Calcula y devuelve el histograma acumulado de un vector de números reales, usando como principal
     herramienta la parelización de cálculos de oneTBB.
     @param input        Vector de entrada de números reales
     @param N_BINS       Número de intervalos (particiones)
     @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
     @param enable_print Controla la impresión durante la ejecución del script
     @return Vector con el histograma acumulado obtenido
    */
    std::vector<int> run(std::vector<double>& input, int N_BINS, int THREAD_LIMIT, bool enable_prints) {
        // Desactiva los prints para evitar ninguna alteración posible del tiempo de ejecución medido
        // Solo imprimirá los errores de las excepciones, si hay
        const bool ENABLE_PRINTS = enable_prints;

        oneapi::tbb::global_control control(oneapi::tbb::global_control::max_allowed_parallelism, THREAD_LIMIT);

        std::vector<int> cumul_histogram;
        try {
            // Fase 1 obtener mínimos y máximos
            auto[minres, maxres] = minmax_vector(input); // auto es de C++ 17 y permite desecanpsular un struct múltiple sin definir tipos

            // Fase 2 crear intervalos
            Intervalo intrv[N_BINS];
            interval_gen(minres, maxres, intrv, N_BINS);

            // Fase 3 Comprobar para cada elemento la pertenencia a uno de los intervalos, sumando a un contador del intervalo correspondiente
            std::vector<int> counter; 
            if(USE_INTERVAL_COUNTER_V2) counter = interval_countersV2(input, intrv, N_BINS); // parallel reduce
            else                        counter = interval_counters(input, intrv, N_BINS);   // parallel for

            // Fase 4 Sumar acumulado de contadores
            cumul_histogram = get_cumul_histogram(counter, N_BINS);

            // Fase 5 Impresión de resultados
            if(ENABLE_PRINTS) {
                std::cout << "\nVector min value: " << minres << "\nvector max value: " << maxres << "\n" << (SPACING_PRINT ? "\n" : "");
                for(int i = 0; i < N_BINS; i++) std::cout << "interval" << i << "[" << intrv[i].inf << "," << intrv[i].sup << (intrv[i].right_closed ? "]\n":")\n");
                std::cout << (SPACING_PRINT ? "\n" : "") << "Bins count = [";
                for(int m = 0; m < N_BINS; m++) std::cout << counter[m] << (m+1 == N_BINS ? "":" ");
                std::cout << "] \nCumulative histogram = [";
                for(int n = 0; n < N_BINS; n++) std::cout << cumul_histogram[n] << (n+1 == N_BINS ? "":" ");
                std::cout << "]\n" << std::endl;
            }

        } catch (const char* e) {
            std::cout << e << std::endl;
        }
        return cumul_histogram;
    }
}