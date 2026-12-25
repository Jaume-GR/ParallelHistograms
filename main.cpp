/**
Main.cpp

Archivo principal del proyecto, desde aqui se lanzan y se ponen a prueba
los distintos experimentos.

Este script conforma un banco de pruebas independiente capaz de generar
datos de tamaño variable y en general distintas configuraciones que permiten
estudiar el comportamiento de los scripts de cálculo del histograma acumulado
bajo diferentes situaciones.
*/
#include "sequentialHistograms.cpp" // Esto no es una buena práctica pero al solo necesitar 1 función evitamos tener
#include "parallelHistograms.cpp"   // que hacer un .h para cada script solo para (run_parallelHistograms(...)) 
#include <oneapi/tbb/info.h>
#include <algorithm>
#include <iostream>
#include <iomanip>
#include <utility>
#include <vector>
#include <string>
#include <random>
#include <cmath>

#define PRINT_ON_GENERATION false // Activa la impresión de los números durante su generación
#define DEF_PRINTED_DIGITS 2 // de base para facilitar la claridad de las impresiones se limita a 2 los decimales (excepto t. resp.)

struct t_samples {
    std::string name; // test name
    int tested_value; // test value (experiment conditions)
    double time;      // test time
};

struct t_samples_duo {
    std::string name; // test name
    int tested_value; // test value (experiment conditions)
    double seq, par;  // test times
};

// Instancia de un struct anónimo para los valores umbral
struct {
    int SEQ_SIZE_LIMIT_MAGNITUDE = 10e3;
    int SEQ_BINS_LIMIT_MAGNITUDE = 10e2;
} optimal_thresholds; 

enum class Distribution {UNIFORM, SKEWED_9010};

std::mt19937 gen(std::random_device{}());

/** 
PRINT TIME
 Imprime el tiempo en un formato de decimales legible, al terminar restaura el número de decimales
 para no afectar a las impresiones posteriores del programa utilizando el valor de dígitos predeterminado
 @param t Tiempo en segundos
*/
void printTime(double t) {
    std::cout << std::fixed << std::setprecision(3) << ">> Time: " << (t * 1000.0);
    std::cout << std::fixed << std::setprecision(7) << "ms (" << t << "s)" << std::endl;
    std::cout << std::fixed << std::setprecision(DEF_PRINTED_DIGITS);
}

/**
PRINT TIME TABLE (t_samples_duo)
 Imprime los resultados de un vector de structs t_sample_duo en un formato de tabla legible y ordenado.
 Adicionalmente se dibuja una gráfica con símbolos ASCII para representar las cantidades de una forma más gráfica.
 También se indica en una última columna el ganador (aquel con menor tiempo de ejecución).
 @param times_vector   Vector de muestras t_samples_duo a imprimir
 @param print_graphics Activa/Desactiva la impresión del gráfico adjunto a la tabla 
*/
void printTimeTable(std::vector<t_samples_duo>& times_vector, const std::vector<std::string>& coltext, bool print_graphics) { 
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "\n" << coltext[0] << "\t" << coltext[1] << "\t" << coltext[2] << "\tUnit";
    if(print_graphics) {
        std::string sep = "│", g_spacing = "     ", w_spacing = "   ", seqstr = "SEQ", parstr = "PAR", winstr = "Winner";
        int MAX_WIDTH = 15;        
        int MAX_DEV = std::ceil(MAX_WIDTH / 2.0); // Tamaño desde el centro hacia cada lado
        int REF_TIME_SCALE = 100000.0; // Trabajamos en 10us para más precisión
        double max = times_vector[0].seq * REF_TIME_SCALE;
        for(t_samples_duo t : times_vector) { 
            double local_max = std::max(t.seq, t.par) * REF_TIME_SCALE;
            if(local_max > max) max = local_max;
        }
        double ratio = max > 0.0 ? MAX_DEV / std::log1p(max) : 0.0; // Usamos log1p para aplicar la escala logarítmica
        int seqstr_spacing = MAX_DEV - static_cast<int>(seqstr.length()); // Calculamos el espacio de los títulos
        int parstr_spacing = MAX_DEV - static_cast<int>(parstr.length()); // de las columnas, también centramos winner
        int wheadr_spacing = std::ceil((static_cast<int>(winstr.length()) - std::max<int>(seqstr.length(), parstr.length())) / 2) + 1;
        std::cout << g_spacing 
        << std::string(std::max(0, seqstr_spacing), ' ') << seqstr << sep << parstr 
        << std::string(std::max(0, parstr_spacing), ' ') 
        << std::string(std::max(0, wheadr_spacing), ' ') << winstr << std::endl;
        for(t_samples_duo t : times_vector) {
            int symb_qty_seq = std::min<int>(MAX_DEV, std::ceil(ratio * std::log1p(t.seq * REF_TIME_SCALE)));
            int symb_qty_par = std::min<int>(MAX_DEV, std::ceil(ratio * std::log1p(t.par * REF_TIME_SCALE)));
            std::string winner = (t.seq == t.par ? "TIE" : (t.seq > t.par ? parstr : seqstr));
            std::cout << t.name << "\t" << t.seq * 1000.0 << "\t" << t.par * 1000.0 << "\t(ms)" << g_spacing
            << std::string(MAX_DEV - symb_qty_seq, ' ') << std::string(symb_qty_seq, '#') << sep 
            << std::string(symb_qty_par, '#') << std::string(MAX_DEV - symb_qty_par, ' ')
            << w_spacing << winner << std::endl;
        }
    } else {
        for(t_samples_duo t : times_vector) 
            std::cout << t.name << "\t" << t.seq * 1000.0 << "\t" << t.par * 1000.0 << "\t(ms)" << std::endl;
    }
    std::cout << std::fixed << std::setprecision(DEF_PRINTED_DIGITS);
}

/**
PRINT TIME TABLE (t_samples)
 Imprime los resultados de un vector de structs t_sample en un formato de tabla legible y ordenado.
 Adicionalmente se dibuja una gráfica con símbolos ASCII para representar las cantidades de una forma más gráfica.
 @param times_vector   Vector de muestras t_samples a imprimir
 @param print_graphics Activa/Desactiva la impresión del gráfico adjunto a la tabla 
*/
void printTimeTable(std::vector<t_samples>& times_vector, const std::vector<std::string>& coltext, bool print_graphics) {
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "\n" << coltext[0] << "\t\t" << coltext[1] << std::endl;
    if(print_graphics) {
        int MAX_WIDTH = 10; // Cantidad de simbolos máxima (ancho de la gráfica)
        int REF_TIME_SCALE = 100000.0; // Trabajamos en 10us para más precisión
        double max = times_vector[0].time * REF_TIME_SCALE;
        for(t_samples t : times_vector) if(t.time > max) max = t.time;
        double ratio = max > 0.0 ? MAX_WIDTH / std::log1p(max) : 0.0; // Usamos log1p para aplicar la escala logarítmica
        for(t_samples t : times_vector) {
            int symb_qty = std::ceil(ratio * std::log1p(t.time * REF_TIME_SCALE));
            std::cout << " " << t.name << "\t\t" << t.time * 1000.0 << " ms  "
            << std::string(symb_qty, '#') << std::endl;
        }
    } else {
        for(t_samples t : times_vector) 
            std::cout << " " << t.name << "\t\t" << t.time * 1000.0 << " ms"<< std::endl;
    }
    std::cout << std::fixed << std::setprecision(DEF_PRINTED_DIGITS);
}

/**
Generador de números aleatorios
 Permite generar números pseudoaleatorios siguiendo una distribución uniforme o bien una distribución 90/10
 @param min    Valor mínimo que se generará
 @param max    Valor máximo que se generará
 @param dist   Distribución seleccionada
 @param N_BINS Número de intervalos actual
 @param size   Cantidad de números a generar
 @return Vector de reales con los números generados
*/
std::vector<double> random_input_gen(double min, double max, Distribution dist, int N_BINS, int size){
    
    std::vector<double> input(size, 0.0);

    if(dist == Distribution::UNIFORM) {
        std::cout << "\n"; // símbolos: https://en.wikipedia.org/wiki/Box-drawing_characters
        std::cout << "          ┌┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┐          \n";
        std::cout << "┅┅┅┅┅┅┅┅┅┅┥UNIFORM RANDOM NUMBER GENERATOR┝┅┅┅┅┅┅┅┅┅┅\n";
        std::cout << "          └┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┘          \n";
        std::cout << "PRINT_ON_GENERATION: " << (PRINT_ON_GENERATION ? "true" : "false") << "\n";
        std::cout << "MIN:" << min << "\nMAX:" << max << "\n";
        std::cout << "SIZE:" << size << "\n";
        std::cout << "\nGenerating " << size << " pseudo-random numbers...\n";
        if(PRINT_ON_GENERATION) std::cout << "[\n";

        std::uniform_real_distribution<double> uniform_dist(min, max);
        for(int i = 0; i < size; i++) {
            input[i] = uniform_dist(gen);
            if(PRINT_ON_GENERATION) std::cout << std::fixed << std::setprecision(2) << "  " << input[i] << ((i + 1) % 10 == 0 ? "\n" : " ");
        }

        if(PRINT_ON_GENERATION) std::cout << "]\n";

    } else if (dist == Distribution::SKEWED_9010) {
        // Primero se escoje el intervalo que quedará sesgado con un 90% de muestras
        std::uniform_int_distribution<int> unif_int_dist(0, N_BINS-1);
        int skewed_idx = unif_int_dist(gen);

        // Se genera el vector de probabilidades, primero todo con un 10% y luego un 90% al escogido
        std::vector<double> probabilities(N_BINS, 10.0/(N_BINS-1));
        probabilities[skewed_idx] = 90.0;
        std::cout << "\n";
        std::cout << "       ┌┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┐      \n";
        std::cout << "┅┅┅┅┅┅┅┥SKEWED 90 - 10 RANDOM NUMBER GENERATOR┝┅┅┅┅┅┅\n";
        std::cout << "       └┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┘      \n";
        std::cout << "PRINT_ON_GENERATION: " << (PRINT_ON_GENERATION ? "true" : "false") << "\n";
        std::cout << "MIN:" << min << "\nMAX:" << max << "\n";
        std::cout << "SIZE:" << size << "\nN_BINS:" << N_BINS << "\n";
        std::cout << "skewed index:" << skewed_idx << "\n";
        std::cout << "\nprobabilities vector\n[";
        for(int i = 0; i < N_BINS; i++) std::cout << probabilities[i] << (i == N_BINS - 1 ? "]\n" : "  ");
        std::cout << "\nGenerating " << size << " pseudo-random skewed numbers...\n";
        if(PRINT_ON_GENERATION) std::cout << "[\n";

        // Calculamos el tamaño de intervalo y luego generamos los números reales aleatorios sesgados
        double interval_portion = (max - min) / N_BINS;
        std::uniform_real_distribution<double> uniform_real_dist(0, interval_portion);
        int num_qty[N_BINS] = {}, idx = 0;
        for(int i = 0; i < N_BINS; i++){
            num_qty[i] = static_cast<int>(probabilities[i] * size / 100); // Nº muestras que corresponden según la probabilidad del intervalo (*)
            for(int j = 0; j < num_qty[i]; j++) {
                input[idx++] = min + (interval_portion * i) + uniform_real_dist(gen);
                if (PRINT_ON_GENERATION) std::cout << std::fixed << std::setprecision(2) << "  " << input[idx-1] << (idx % 10 == 0 ? "\n" : " ");
            }
        }
        if(PRINT_ON_GENERATION) std::cout << "]\n";
        
        // (*) Cuando la cantidad de muestras es decimal, se pierden en el cast a entero, por eso añadimos las muestras 
        // al intervalo con mayor sesgo para compensar la pérdida de precisión (esto sesga aún más la muestra)
        bool comp = false;
        if((comp = idx < size))
            std::cout << "\nGenerando " << size - idx << " números adicionales para compensar el truncamiento\n"
            << "Compensando sobre intervalo " << skewed_idx+1 << "  prob.original: " << probabilities[skewed_idx]
            << "  prob.final est.: " << ((num_qty[skewed_idx] + size - idx) * 100.0 / size) << std::endl;
        while(idx < size) input[idx++] = min + (interval_portion * skewed_idx) + uniform_real_dist(gen);
        std::shuffle(input.begin(), input.end(), gen); // Mezclamos los números del vector para no tenerlos ordenados por intervalos

        if(comp) {
            std::cout << "\nprobabilities\t";
            for(int i = 0; i < N_BINS; i++) std::cout << probabilities[i] << (i == N_BINS - 1 ? "\n" : "  ");
            int countchecker[N_BINS] = {};
            for(int i = 0; i < size; i++) countchecker[static_cast<int>((input[i] - min) / interval_portion)] += 1;
            std::cout << "probab. final\t";
            for(int i = 0; i < N_BINS; i++) std::cout << (100.0 * countchecker[i] / size) << (i == N_BINS - 1 ? "\n" : "  ");
        }
    }
    std::cout << "\nGeneration finished.\n";

    std::cout << "┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅┅\n" << std::endl;
    return input;
}

/**
INPUT DATA DISTRIBUTION TEST
 Este test ejecuta el cálculo de los histogramas tanto secuencial como paralelo bajo dos escenarios
 uno es usando un vector de números generados aleatoriamente mediante la distribución uniforme y otra
 usando la distribución sesgada 90/10.
 @param MIN          Valor mínimo de la muestra de números a generar
 @param MAX          Valor máximo de la muestra de números a generar
 @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
 @param N_BINS       Cantidad de intervalos (particiones)
 @param SIZE         Cantidad de números de la muestra a generar
 @param enable_print Controla la impresión interna de los métodos histograma tanto el secuencial como el paralelo
*/
void input_data_distribution_test(double MIN, double MAX, int THREAD_LIMIT, int N_BINS, int SIZE, int REPS, bool enable_print) {
    
    std::cout << "\n\n══════════ INPUT DATA DISTRIBUTION TEST [UNIFORM VS SKEWED_9010] ══════════" << std::endl;

    int d2t_qty = 2;
    Distribution distributions2test[d2t_qty] = {Distribution::UNIFORM, Distribution::SKEWED_9010};
    std::vector<t_samples_duo> t(d2t_qty);
    t[0].name = "UNIFORM   ";
    t[1].name = "SKEWED9010";

    std::vector<double> input; // Vector de números
    for(int i = 0; i < d2t_qty; i++) {
        std::cout << (i == 0 ? "" : "\n") << "\n#### STAGE " << i + 1 << " ####\n";
        input = random_input_gen(MIN, MAX, distributions2test[i], N_BINS, SIZE);
        
        t[i].seq = 0;
        t[i].par = 0;
        REPS = std::max(1, REPS); // Como mínimo una ejecución
        for(int j = 0; j < REPS; j++) {
            if(j == 0) std::cout << "# RUNNING: sequential histograms";
            tbb::tick_count t0 = tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_seq = sequentialHistograms::run(input, N_BINS, enable_print);
            tbb::tick_count t1 = tbb::tick_count::now(); // Fin de la medición
            t[i].seq += (t1 - t0).seconds();

            if(j == 0) std::cout << "\n# RUNNING: parallel histograms";
            tbb::tick_count t2= tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_par = parallelHistograms::run(input, N_BINS, THREAD_LIMIT, enable_print);
            tbb::tick_count t3 = tbb::tick_count::now(); // Fin de la medición
            t[i].par += (t3 - t2).seconds();
        }
        t[i].seq = t[i].seq / REPS;
        t[i].par = t[i].par / REPS;
        printTime(t[i].seq);
        printTime(t[i].par);
        std::cout << "─────────────────────────────────" << std::endl;
    }

    printTimeTable(t, {"Experiment", "Seq.", "Par."}, true);
    std::cout << "═══════════════════════════════════════════════════════════════════════════" << std::endl;
    std::cout << "                                END OF TEST                              \n" << std::endl;

}

/**
GRANULARITY ON PARALLELISM TEST
 Este test ejecuta el método para calcular el histograma paralelo bajo distinta cantidad
 de intervalos, proporcionados por el vector N_BINS.
 @param MIN          Valor mínimo de la muestra de números a generar
 @param MAX          Valor máximo de la muestra de números a generar
 @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
 @param N_BINS       Vector con las cantidades de intervalos (particiones) a probar
 @param SIZE         Cantidad de números, tamaño del vector a generar
 @param enable_print Controla la impresión interna del método histograma paralelo
*/
void granularity_parallelism_test(double MIN, double MAX, int THREAD_LIMIT, std::vector<int> N_BINS, int SIZE, int REPS, bool enable_print) {
    
    std::cout << "\n\n══════════════ GRANULARITY ON PARALLELISM TEST ═════════════" << std::endl;

    std::vector<t_samples> t(N_BINS.size());
    
    // Generamos un vector de números fijo siguiendo una distribución uniforme 
    // (N_BINS es irrelevante en la uniforme por eso se ha puesto -1)
    std::vector<double> input = random_input_gen(MIN, MAX, Distribution::UNIFORM, -1, SIZE);
    
    for(int i = 0; i < N_BINS.size(); i++) {
        std::cout << "# (TESTING " << N_BINS[i] << " BINS) RUNNING: parallel histograms";
        for(int j = 0; j < REPS; j++) {
            tbb::tick_count t0 = tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_par = parallelHistograms::run(input, N_BINS[i], THREAD_LIMIT, enable_print);
            tbb::tick_count t1 = tbb::tick_count::now(); // Fin de la medición
            t[i].time += (t1 - t0).seconds();
        }
        t[i].time = t[i].time / REPS;
        t[i].name = std::to_string(N_BINS[i]) + "B";
        t[i].tested_value = N_BINS[i];
        printTime(t[i].time);
    }

    printTimeTable(t, {"Granul.", "Par.Time"}, true);
    std::cout << "════════════════════════════════════════════════════════════" << std::endl;
    std::cout << "                        END OF TEST                       \n" << std::endl;
}

/**
INPUT SIZE VARIATION TEST
 Ejecuta para cada cantidad de números indicada en el vector SIZE, el generador de números pseudoaleatorios
 y los métodos de histograma, tanto secuencial como paralelo.
 @param MIN          Valor mínimo de la muestra de números a generar
 @param MAX          Valor máximo de la muestra de números a generar
 @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
 @param N_BINS       Cantidad de intervalos (particiones)
 @param SIZE         Vector con las cantidades de números a generar en cada experimento
 @param REPS         Número de repeticiones de cada experimento, condiciona la precisión del tiempo medio final
 @param enable_print Controla la impresión interna de los métodos histograma tanto el secuencial como el paralelo
 @return Vector de muestras
*/
std::vector<t_samples_duo> input_size_variation_test(double MIN, double MAX, int THREAD_LIMIT, int N_BINS, std::vector<int> SIZE, int REPS, bool enable_print) {
    
    std::cout << "\n\n═════════════════ INPUT SIZE VARIATION TEST ════════════════" << std::endl;
    
    std::vector<t_samples_duo> t(SIZE.size());

    for(int i = 0; i < SIZE.size(); i++) {
        std::cout << (i == 0 ? "" : "\n") << "\n#### RUN SIZE[" << i << "] " << SIZE[i] << " numbers ####\n";
        std::vector<double> input = random_input_gen(MIN, MAX, Distribution::UNIFORM, -1, SIZE[i]);
        t[i].seq = 0;
        t[i].par = 0;
        REPS = std::max(1, REPS); // Como mínimo una ejecución
        for(int j = 0; j < REPS; j++) {
            if(j == 0) std::cout << "# RUNNING: sequential histograms";
            tbb::tick_count t0 = tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_seq = sequentialHistograms::run(input, N_BINS, enable_print);
            tbb::tick_count t1 = tbb::tick_count::now(); // Fin de la medición
            t[i].seq += (t1 - t0).seconds();
           
            if(j == 0) std::cout << "\n# RUNNING: parallel histograms\n";
            tbb::tick_count t2= tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_par = parallelHistograms::run(input, N_BINS, THREAD_LIMIT, enable_print);
            tbb::tick_count t3 = tbb::tick_count::now(); // Fin de la medición
            t[i].par += (t3 - t2).seconds();
        }
        t[i].seq = t[i].seq / REPS;
        t[i].par = t[i].par / REPS;
        t[i].name = std::to_string(SIZE[i]);
        t[i].tested_value = SIZE[i];
        printTime(t[i].seq);
        printTime(t[i].par);
        std::cout << "─────────────────────────────────" << std::endl;
    }

    printTimeTable(t, {"Size", "Seq.", "Par."}, true);
    std::cout << "════════════════════════════════════════════════════════════" << std::endl;
    std::cout << "                        END OF TEST                       \n" << std::endl;
    return t;
}

/**
N_BINS VARIATION TEST
 Ejecuta para cada cantidad de intervalos indicada en el vector N_BINS, el generador de números pseudoaleatorios
 y los métodos de histograma, tanto secuencial como paralelo.
 @param MIN          Valor mínimo de la muestra de números a generar
 @param MAX          Valor máximo de la muestra de números a generar
 @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
 @param N_BINS       Vector con las cantidades de intervalos a utilizar en cada experimento
 @param SIZE         Cantidad de números, tamaño del vector a generar
 @param REPS         Número de repeticiones de cada experimento, condiciona la precisión del tiempo medio final
 @param enable_print Controla la impresión interna de los métodos histograma tanto el secuencial como el paralelo
 @return Vector de muestras
*/
std::vector<t_samples_duo> N_bins_variation_test(double MIN, double MAX, int THREAD_LIMIT, std::vector<int> N_BINS, int SIZE, int REPS, bool enable_print) {
    
    std::cout << "\n\n═══════════════════ N BINS VARIATION TEST ══════════════════" << std::endl;

    std::vector<t_samples_duo> t(N_BINS.size());
    
    // Generamos un vector de números fijo siguiendo una distribución uniforme 
    // (N_BINS es irrelevante en la uniforme por eso se ha puesto -1)
    std::vector<double> input = random_input_gen(MIN, MAX, Distribution::UNIFORM, -1, SIZE);
    
    for(int i = 0; i < N_BINS.size(); i++) {
        t[i].seq = 0;
        t[i].par = 0;
        REPS = std::max(1, REPS); // Como mínimo una ejecución
        for(int j = 0; j < REPS; j++) {
            if(j == 0) std::cout << "# (TESTING " << N_BINS[i] << " BINS, " << REPS << " REPS) RUNNING: sequential histograms";
            tbb::tick_count t0 = tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_seq = sequentialHistograms::run(input, N_BINS[i], enable_print);
            tbb::tick_count t1 = tbb::tick_count::now(); // Fin de la medición
            t[i].seq += (t1 - t0).seconds();

            if(j == 0) std::cout << "\n# (TESTING " << N_BINS[i] << " BINS, " << REPS << " REPS) RUNNING: parallel histograms\n";
            tbb::tick_count t2 = tbb::tick_count::now(); // Inicio de la medición
            std::vector<int> res_par = parallelHistograms::run(input, N_BINS[i], THREAD_LIMIT, enable_print);
            tbb::tick_count t3 = tbb::tick_count::now(); // Fin de la medición
            t[i].par += (t3 - t2).seconds();
        }
        t[i].seq = t[i].seq / REPS;
        t[i].par = t[i].par / REPS;
        t[i].name = std::to_string(N_BINS[i]) + "B";
        t[i].tested_value = N_BINS[i];
        printTime(t[i].seq);
        printTime(t[i].par);
        // std::cout << "──────────────────────────────" << std::endl;
    }

    printTimeTable(t, {"Granul.", "Seq.", "Par."}, true);
    std::cout << "════════════════════════════════════════════════════════════" << std::endl;
    std::cout << "                        END OF TEST                       \n" << std::endl;
    return t;
}

/**
OPTIMAL CUMULATIVE HISTOGRAM FUNCTION
 A partir de un vector de entrada y la cantidad de intervalos (N_BINS), ejecuta el método más adecuado
 (en términos de tiempo de ejecución) para abordar el cálculo, para ello considera el límite óptimo
 establecido en 'optimal_thresholds'.
 @param input        Vector de reales con los números generados
 @param N_BINS       Cantidad de intervalos (particiones)
 @param THREAD_LIMIT Número de hilos de la CPU que potencialmente se utilizarán para paralelizar el trabajo
 @param enable_print Controla la impresión interna de los métodos histograma tanto el secuencial como el paralelo
 @return Vector con el histograma acumulado
 */
std::vector<int> optimal_cumulativeHistogram(std::vector<double>& input, int N_BINS, int THREAD_LIMIT, bool enable_print) {
    std::cout << "\n\n"; // símbolos: https://en.wikipedia.org/wiki/Box-drawing_characters
    std::cout << "              ┌───────────────────────────────────────┐              \n";
    std::cout << "━━━━━━━━━━━━━━┥ OPTIMAL CUMULATIVE HISTOGRAM FUNCTION ┝━━━━━━━━━━━━━━\n";
    std::cout << "              └───────────────────────────────────────┘              \n";
    std::cout << "\nTHRESHOLD VALUES\n";
    std::cout << "──────────────────────────────────────────────────────\n";
    std::cout << "Size limit magnitude for sequential execution: "  << optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE << "\n";
    std::cout << "NBINS limit magnitude for sequential execution: " << optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE << "\n";
    std::cout << "──────────────────────────────────────────────────────\n\n";
    std::cout << "Actual Input vector SIZE = " << input.size() << "\n";
    std::cout << "Actual Number of BINS = " << N_BINS << "\n\n";

    bool exceeded_size_limit = (input.size() / optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE) > 1;
    bool exceeded_bins_limit = (N_BINS / optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE) > 1;
    
    if(exceeded_size_limit) std::cout << "(!) Exceeded size limit magnitude (" << input.size() << " > " << optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE << ")\n";
    if(exceeded_bins_limit) std::cout << "(!) Exceeded bins limit magnitude (" << N_BINS       << " > " << optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE << ")\n";
    
    std::vector<int> cumul_histogram;
    if(exceeded_size_limit || exceeded_bins_limit) {
        std::cout << "\nExecuting parallelHistograms...\n";
        cumul_histogram = parallelHistograms::run(input, N_BINS, THREAD_LIMIT, enable_print);
    } else {
        std::cout << "Executing sequentialHistograms...\n";
        cumul_histogram = sequentialHistograms::run(input, N_BINS, enable_print);
    }

    // Imprime el resultado, en caso de ser muy largo imprime un resumen
    std::cout << "\nCumulative histogram = ["; 
    int idx = 0, nprints = N_BINS > 50 ? 50 : N_BINS;
    std::cout << (N_BINS > 10 ? "\n" : "");
    if(nprints != N_BINS){
        int cut = std::ceil(nprints * (2.0 / 3.0));
        for(int i = 0; i < cut; i++) std::cout << cumul_histogram[i] << (i+1 == cut ? "... " : "") << (++idx % 10 == 0 ? "\n" : " ");
        for(int j = N_BINS - nprints + cut; j < N_BINS; j++) std::cout << cumul_histogram[j] << (j+1 == N_BINS ? "]" : " ") << (++idx % 10 == 0 ? "\n" : "");
    } else {
        for(int n = 0; n < nprints; n++) std::cout << cumul_histogram[n] << (n+1 == N_BINS ? "]" : " ") << (++idx % 10 == 0 ? "\n" : "");
    }

    std::cout << "\n\nReturning cumulative histogram.\n";
    std::cout << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" << std::endl;
    return cumul_histogram;
}

/**
GET OPTIMAL LIMIT
 A partir de un vector de muestras duo (secuencial + paralelo) de un experimento,
 interpreta los datos y obtiene el límite de magnitud máximo *aproximado* a partir 
 del cual resulta más óptimo empezar a utilizar una ejecución paralela.
 
 Presupone que los valores de test de los experimentos en el vector están ordenados,
 es decir: t[i].tested_value < t[i+1].tested_value < ... < t[n-1].tested_value

 @param times_vector        Vector de muestras t_samples_duo
 @param prioritize_parallel Cuando vale 'true', se prioriza la ejecución paralela ante empates o situaciones de alternancia
 @return Límite de magnitud máximo recomendado para una ejecución secuencial óptima
*/
int get_optimal_limit(std::vector<t_samples_duo>& times_vector, bool prioritize_parallel) {
    if(times_vector.size() == 0) return 0; // 0 -> no habrá límite
    
    // Itera como máximo hasta t[1], de esa forma: límite = t[i-1] = t[1-1] = t[0]
    int idx = times_vector.size();
    for(int i = times_vector.size() - 1; i > 0; i--) {
        if(times_vector[i].par < times_vector[i].seq){
            idx = i;
            if(!prioritize_parallel) break; // Prioriza secuencial
        }
    }
    return times_vector[(idx-1)].tested_value;
}

int main() {
    /************************ PARÁMETROS GENERALES **************************/
     double MIN = 0; // Número mínimo que se generará dentro del vector
     double MAX = 9; // Número máximo que se generará dentro del vector
    
    // Establecemos el límite de hilos a los disponibles en la máquina
    const int THREAD_LIMIT = oneapi::tbb::info::default_concurrency();

    // Selector de ejecución, permite escoger qué tests se ejecutarán
    const bool EXECUTE_INP_DATA_DISTR = false;
    const bool EXECUTE_GRANULAR_PARAL = false;
    const bool EXECUTE_INP_SIZE_VARIA = true;
    const bool EXECUTE_NUM_BINS_VARIA = false;
    const bool EXECUTE_OPTIMAL_HISTOG = false;

    const bool USE_HARDCODED_LIMITS = false; // si 'true' se usan los límites predeterminados en lugar de calcularlos
    const bool PREFER_PARALLEL_EXEC = true;  // Preferir una ejecución paralela siempre que sea posible
    /************************************************************************/

    // ########## INPUT DATA DISTRIBUTION TEST [UNIFORM VS SKEWED_9010] ##########
    if(EXECUTE_INP_DATA_DISTR) {
        int N_BINS = 4; // Número de intervalos
        int SIZE = 50;  // Cantidad de números a generar
        input_data_distribution_test(MIN, MAX, THREAD_LIMIT, N_BINS, SIZE, 15, true);
    }

    // ########## GRANULARITY ON PARALLELISM TEST ##########
    if(EXECUTE_GRANULAR_PARAL) {
        int SIZE = 50;
        std::vector<int> N_BINS = {4, 8, 16, 32, 100, 1000, 4096};
        granularity_parallelism_test(MIN, MAX, THREAD_LIMIT, N_BINS, SIZE, 15, false);
    }

    // ########## INPUT SIZE VARIATION TEST ##########
    std::vector<t_samples_duo> t_size_vect;
    if(EXECUTE_INP_SIZE_VARIA) {
        int N_BINS = 4;
        std::vector<int> SIZE = {10, 100, 1000, 10000, 100000, 1000000, 5000000};
        t_size_vect = input_size_variation_test(MIN, MAX, THREAD_LIMIT, N_BINS, SIZE, 5, false);

    }

    // ########## NBINS VARIATION TEST ##########
    std::vector<t_samples_duo> t_bins_vect;
    if(EXECUTE_NUM_BINS_VARIA) {
        int SIZE = 100;
        std::vector<int> N_BINS = {4, 8, 16, 32, 100, 1000, 4096};
        t_bins_vect = N_bins_variation_test(MIN, MAX, THREAD_LIMIT, N_BINS, SIZE, 5, false);
    }
    
    // Obtención de los límites en tiempo de ejecución, esto se ejecutará si el uso de los límites predeterminados 
    // está desactivado y si se ha ejecutado alguno de los tests que proporcionan las muestras sobre las que obtener
    // el límite actualizado
    if(!USE_HARDCODED_LIMITS && (EXECUTE_INP_SIZE_VARIA || EXECUTE_NUM_BINS_VARIA)){
        if(!t_size_vect.empty())
            optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE = get_optimal_limit(t_size_vect, PREFER_PARALLEL_EXEC);
        if(!t_bins_vect.empty()) 
            optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE = get_optimal_limit(t_bins_vect, PREFER_PARALLEL_EXEC);
    }

    // Como podemos ver en los resultados de la ejecución de los tests de variación,
    // la ejecución secuencial és más rápida para vectores de pequeño tamaño o con pocos contenedores,
    // en nuestro caso hasta vectores del orden de 10e3 y contenedores hasta el orden de 10e2 
    // (ver documento). Considerando estos resultados como punto de referencia desarrollamos
    // el siguiente algoritmo que discrimina la ejecución de un método u otro en función del tamaño
    // de vector y el número de contenedores.

    // ########## OPTIMAL CUMULATIVE HISTOGRAM FUNCTION ##########
    if(EXECUTE_OPTIMAL_HISTOG) {
        // Generador de configuraciones
        std::uniform_int_distribution<int> skewed_coin_flip(0, 3);
        std::uniform_int_distribution<int> dist_bins_seq(4, optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE);
        std::uniform_int_distribution<int> dist_bins_par(optimal_thresholds.SEQ_BINS_LIMIT_MAGNITUDE, 8192);
        std::uniform_int_distribution<int> dist_size_seq(10, optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE);
        std::uniform_int_distribution<int> dist_size_par(optimal_thresholds.SEQ_SIZE_LIMIT_MAGNITUDE, 5000000);

        int N_BINS = skewed_coin_flip(gen) < 3 ? dist_bins_seq(gen) : dist_bins_par(gen);
        int SIZE   = skewed_coin_flip(gen) < 3 ? dist_size_seq(gen) : dist_size_par(gen);
        std::vector<double> input = random_input_gen(MIN, MAX, Distribution::UNIFORM, -1, SIZE);
        
        std::vector<int> cumul_histogram = optimal_cumulativeHistogram(input, N_BINS, THREAD_LIMIT, false);
    }

    std::cout << "\nmain() end\n" << std::endl;
} 
