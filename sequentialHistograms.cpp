/**
* sequentialHistograms.cpp
*
* Implementación secuencial de una solución para el problema
* de los histogramas acumulativos escrita en C++.
*/
#include <iostream>
#include <vector>

namespace sequentialHistograms {
    // Se utilizan constexpr ya que los #define no se restringen solo al ámbito del namespace
    constexpr bool SPACING_PRINT = false;

    // Struct que conforma un intervalo
    struct Intervalo {
        double inf, sup;
        bool right_closed; // solo derecha ya que todos los intervalos están cerrados por la izquierda en la práctica
        bool pertenece(double a) {
            return (inf <= a && ((right_closed && a <= sup) || (!right_closed && a < sup)));
        }
    };

    /**
    Obtiene mediante un recorrido secuencial el máximo y el mínimo de un vector de doubles.
     @param  v Vector de entrada
     @return Struct con los valores min y máx
    */
    auto minmax_vector(std::vector<double>& v) { // El & toma el valor pasado por parámetro sin copiar inecesariamente el vector
        if(v.empty()) throw "Error: el vector de entrada está vacío.";
        struct res {double min, max;};
        double minval = v[0];
        double maxval = v[0];
        for(double a : v) {
            if(a < minval) minval = a;
            if(a > maxval) maxval = a; 
        }
        return res{minval, maxval};
    }

    /**
    RUN (main function)
     Calcula y devuelve el histograma acumulado de un vector de números reales, de forma secuencial.
     @param input        Vector de entrada de números reales
     @param N_BINS       Número de intervalos (particiones)
     @param enable_print Controla la impresión durante la ejecución del script
     @return Vector con el histograma acumulado obtenido
    */
    std::vector<int> run(std::vector<double>& input, int N_BINS, bool enable_prints) {
        // Desactiva los prints para evitar ninguna alteración posible del tiempo de ejecución medido
        // Solo imprimirá los errores de las excepciones, si hay
        const bool ENABLE_PRINTS = enable_prints;

        std::vector<int> cumul_histogram(N_BINS, 0);

        try{
            // Fase 1 obtener mínimos y máximos
            auto[minres, maxres] = minmax_vector(input); // auto es de C++ 17 y permite desecanpsular un struct múltiple sin definir tipos
            
            // Fase 2 crear intervalos
            Intervalo intrv[N_BINS];
            double diff = maxres - minres;
            double quart = diff/N_BINS;
            for(int i = 0; i < N_BINS; i++) {
                double inf = minres + (i * quart);
                double sup = inf + quart;
                intrv[i] = {inf, sup, sup >= maxres};
                // std::cout << "interval" << i << "[" << inf << "," << sup << (intrv[i].right_closed ? "]":")") << std::endl;
            }

            // Fase 3 Comprobar para cada elemento la pertenencia a uno de los intervalos, sumando a
            // un contador del intervalo correspondiente y finalmente al contador de histograma acumulado
            int counts[N_BINS] = {};
            for(int j = 0; j < N_BINS; j++){
                for(double a : input){
                    if(intrv[j].pertenece(a)) counts[j] += 1;
                }
                cumul_histogram[j] = counts[j] + (j == 0 ? 0 : cumul_histogram[j-1]);
            }

            // Fase 4 Impresión de resultados
            if(ENABLE_PRINTS) {
                std::cout << "\nVector min value: " << minres << "\nvector max value: " << maxres << "\n" << (SPACING_PRINT ? "\n" : "");
                for(int i = 0; i < N_BINS; i++) std::cout << "interval" << i << "[" << intrv[i].inf << "," << intrv[i].sup << (intrv[i].right_closed ? "]\n":")\n");
                std::cout << (SPACING_PRINT ? "\n" : "") << "Bins count = [";
                for(int m = 0; m < N_BINS; m++) std::cout << counts[m] << (m+1 == N_BINS ? "":" ");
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