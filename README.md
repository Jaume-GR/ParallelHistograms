<h1> ParallelHistograms </h1>
<h2>Índice</h2>

- [Introducción e implementación](#introducción-e-implementación)
- [ParallelHistograms.cpp](#parallelhistogramscpp)
  - [Obtención de los valores mínimo y máximo del vector](#obtención-de-los-valores-mínimo-y-máximo-del-vector)
  - [Creación de intervalos](#creación-de-intervalos)
  - [Conteo de muestras por intervalo](#conteo-de-muestras-por-intervalo)
  - [Vector de histograma acumulado](#vector-de-histograma-acumulado)
  - [Impresión de resultados](#impresión-de-resultados)
- [SequentialHistograms.cpp](#sequentialhistogramscpp)
- [Main.cpp](#maincpp)
  - [Estructuras y tipos de datos](#estructuras-y-tipos-de-datos)
  - [Control de ejecuciones](#control-de-ejecuciones)
  - [Impresión](#impresión)
    - [Impacto de la impresión y parámetro enable\_print](#impacto-de-la-impresión-y-parámetro-enable_print)
    - [Métodos de impresión y formato de los números](#métodos-de-impresión-y-formato-de-los-números)
  - [Generador aleatorio y distribuciones](#generador-aleatorio-y-distribuciones)
    - [Distribución Uniforme](#distribución-uniforme)
    - [Distribución Sesgada 90-10](#distribución-sesgada-90-10)
    - [Control de la impresión del vector](#control-de-la-impresión-del-vector)
  - [Tests](#tests)
    - [Test 1: Impacto de la distribución de los datos sobre el rendimiento](#test-1-impacto-de-la-distribución-de-los-datos-sobre-el-rendimiento)
    - [Test 2: Granularidad en el paralelismo](#test-2-granularidad-en-el-paralelismo)
  - [Obtención de límites](#obtención-de-límites)
    - [Límite 1: Test de variación del tamaño de los datos](#límite-1-test-de-variación-del-tamaño-de-los-datos)
    - [Límite 2 (extra): Test de variación del número de particiones](#límite-2-extra-test-de-variación-del-número-de-particiones)
    - [Estabilidad de los resultados](#estabilidad-de-los-resultados)
    - [Consideraciones](#consideraciones)
    - [Extracción de los límites](#extracción-de-los-límites)
  - [Selector del método óptimo para el cálculo del histograma acumulado](#selector-del-método-óptimo-para-el-cálculo-del-histograma-acumulado)
    - [Generador de configuraciones](#generador-de-configuraciones)
- [Acerca de la IA](#acerca-de-la-ia)

## Introducción e implementación
Este proyecto tiene como objetivo analizar y evaluar, mediante distintas pruebas de ejecución, las ventajas y limitaciones de la paralelización de código. Para ello, se ha utilizado la biblioteca oneTBB, que facilita la distribución de tareas entre múltiples hilos de ejecución.

Más allá de que el objetivo sea mostrar las funciones de oneTBB y que, al estar escritas en C++, el histograma acumulativo paralelo también deba estarlo, tanto el histograma secuencial como el paralelo han sido implementados en C++, primero por que es la forma más justa de comparar rendimiento: distintos lenguajes pueden tardar más o menos a realizar la misma función, y segundo por un objetivo personal de querer aprender más sobre C++ y su sintaxis.

El proyecto consta de 3 archivos:
- `main.cpp` desde este se lanzan los tests y los otros dos scripts.
- `parallelHistograms.cpp` implementa el cálculo del histograma acumulado mediante paralelización.
- `sequentialHistograms.cpp` implementación secuencial del cálculo del histograma acumulado.

## ParallelHistograms.cpp
En *parallelHistograms.cpp* se encuentra toda la lógica que permite trabajar usando la paralelización a partir de los hilos del procesador gracias a la librería de oneTBB.

La implementación se divide en 5 fases:
1. Obtención de los valores mínimo y máximo del vector
2. Creación de los intervalos
3. Comprobación de pertenencia al intervalo y conteo de muestras
4. Obtención del histograma acumulado a partir del contador de muestras
5. Extra: Impresión de los resultados

En los siguientes apartados se explican cada uno de ellos.

### Obtención de los valores mínimo y máximo del vector
Para poder llegar a tener el vector dividido en intervalos de igual tamaño necesitamos conocer el valor máximo y mínimo del vector, para ello, se ha implementado la función `minmax_vector()`.

Esta función recibe como parámetro el vector de números reales generados aleatoriamente en las funciones del *main.cpp*. A partir de este vector utiliza la función *parallel_reduce()* para encontrar el máximo y el mínimo.
Para almacenar ambos valores se ha definido dentro de la función un *struct* llamado `duo` con las variables reales `min` y `max`.

En este caso *parallel_reduce()* permite paralelizar el cálculo del mínimo y el máximo mediante el acceso, comprobación y combinación de los valores del vector a partir de un rango definido por su tamaño.

***Parallel_reduce()*** realiza una reducción en árbol, toma subrangos del *blocked_range* definido y aplica las funciones de procesado y combinación para ir obteniendo mínimos y máximos locales. Al realizar la combinación sucesiva de estos resultados parciales a lo largo del árbol, se acaba obteniendo un único par de valores correspondiente al mínimo y al máximo globales del vector.

Aspectos de la implementación del *parallel_reduce()* para el cálculo del mínimo y máximo:
- **Iterador**: *Parallel_reduce()* itera sobre un rango definido por `blocked_range(0, v.size())` donde v.size() es el tamaño del vector. 
- Su **valor de inicialización** (elemento neutro) es un *struct*
que contiene $+\infty$ como mínimo inicial y $-\infty$ como
máximo inicial, esto nos asegura que al iniciar la función cualquier valor entrante se establecerá como nuevo máximo o mínimo según corresponda.
- La **función de procesado** simplemente verifica si el elemento actual és mayor al máximo o menor al mínimo, de ser así actualiza el máximo local y posteriormente lo devuelve.
- La **función de combinación** permite obtener un resultado único a partir de dos resultados parciales, este devuelve el resultado con los valores más extremos entre ambos resultados, esto es: el máximo más grande y el mínimo más pequeño de ambos *structs*.

### Creación de intervalos
Para poder representar un intervalo se ha definido el *struct* global **Intervalo** (esto también aplica para el script secuencial *sequentialHistograms.cpp)*:

```cpp
// Struct que conforma un intervalo
struct Intervalo {
    double inf, sup;
    bool right_closed; 
    bool pertenece(double a) {
            return (inf <= a && ((right_closed && a <= sup) || (!right_closed && a < sup)));
        }
    };
```
Observamos que disponemos del valor inferior (`inf`) y superior (`sup`) del intervalo así como de un booleano llamado `right_closed` y una función de evaluación llamada `pertenece`. 

El booleano toma este nombre para poder tratar diferente a los intervalos según su tipo en la función `pertenece`. Destacar que su nombre solo contempla el cierre por la derecha, esto es debido a que, por definición, todos los intervalos del vector están cerrados por la izquierda en la práctica, es decir tienen el formato **[a,b)**, exceptuando el úlimo intervalo que será el único que es cerrado pues su valor máximo debe de estar contenido dentro del intervalo (**[a,b]**), de esta modo los intervalos del vector tendrán esta forma:
```cpp
Intervalo intrv[4] = {[min, b), [c, d), [e, f), [g, max]}
```
<em><small>En este ejemplo N_BINS = 4, aunque el formato es extrapolable a cualquier tamaño.</small></em>

<br>

Una vez conocemos el máximo y el mínimo del vector a partir de la función anterior *minmax_vector()* podemos proceder a trocear dicho vector en intervalos iguales, la función `interval_gen()` se encarga de ello.

*interval_gen()* recibe por parámetro los valores mínimos y máximos así también como el array de Intervalos inicializado `intrv[]` y el número de particiones a realizar `N_BINS`. A partir de estos ejecuta un *parallel_for()* que los generará.

El `parallel_for()` intenta paralelizar un proceso iterativo mediante la división en subrangos, de forma similar a como lo hacía el *parallel_reduce()* del apartado anterior, con la diferencia de que este solo implementa la parte de repartición de la tarea en subrangos y la función de procesado, no la combinación de resultados parciales.

A diferencia del apartado anterior, hemos especificado explícitamente los índices inicial y final del rango de iteración, sin necesidad de utilizar un *blocked_range()*.

De esta forma el *parallel_for()* utilizado cuenta con los siguientes parámetros:
- **Valores del rango de iteración**: al estar iterando sobre el array de intervalos los parámetros de rango serán `0` y `N_BINS` como inicio y fin, respectivamente.
- **Función de procesado**: en cada iteración, la función ejecutará la inicialización del intervalo correspondiente, esto es:<br>
  
    ```cpp
    intrv[i] = {inf, sup, i == N_BINS-1};
    ```
    Donde *inf* y *sup* se calculan a partir del tamaño del intervalo (*quart*), el mínimo del vector (*minres*) y el número de intervalo en cuestión.

    Notar que hemos utilizado la expresión [&] para indicar a la función que estamos utilizando variables declaradas fuera del *parallel_for()*.

### Conteo de muestras por intervalo
A partir de los intervalos creados podemos proceder a contar los números del vector de entrada que pertenecen a cada uno.
Para ello utilizamos las funciones `interval_countersV2()` o `interval_counters()` en su defecto.

La función de ambas es la de recorrer los números del vector y comprobar su pertenencia a cada uno de los intervalos, esto es una combinación de bucles anidados.

Inicialmente se implemento `interval_counters()`, este utiliza un *parallel_for()* para iterar paralelamente sobre los contenedores `N_BINS`, en cada iteración, su función de procesamiento ejecuta a su vez un for que recorre todo el vector de números mientras va comprobando cuáles pertecen al intervalo de esa iteración.

Por otro lado, `interval_countersV2()` aborda el problema al revés, itera primero sobre los elementos del vector (rango 0, `v.size`) y luego en cada iteración, recorre los diferentes `N_BINS` comprobando a qué intervalo pertenece ese número en cuestión. El planteamiento de este abordaje mediante un *parallel_for* como en el *interval_counters()* anterior presenta la problemática de que los contadores van ligados a los intervalos (*N_BINS*) y que, por tanto, múltiples hilos ejecutando la comprobación de pertenencia pueden comprometer la integridad de la variable de contadores compartida. Es decir presenta una *race condition*.

Para evitar esta problemática, *interval_countersV2()* hace uso de un *parallel_reduce()*, de modo que paraleliza la tarea en subrangos, comprueba la pertenencia de los números a los intervalos y devuelve el contador local. Estos contadores locales son en esencia los resultados parciales y se agrupan mediante la función de combinación, hasta que eventualmente se llega al vector de contadores local.

Los parámetros del `interval_countersV2()` son los siguientes:
- **Rango inicial**: se determina el rango con un *blocked_range(0, v.size())* donde *v.size()* es el tamaño del vector.
- **Función de procesamiento**: ejecuta en cada hilo, un for secuencial que recorre, para ese número concreto, los diferentes intervalos, comprobando a cuál pertenece.
- **Función de combinación**: una vez se dispone de dos contadores locales (`local_counters`, resultados parciales) se ejecuta la función de combinación, esta recorre ambos vectores de contadores y suma sus componentes, obteniendo así un único vector de contadores actualizado.

A primera vista, si enfrentamos ambas funciones observamos que el coste computacional de ambas en el peor caso es el mismo:
- `interval_counters()` = $\mathcal{O}(n \cdot m)$
- `interval_countersV2()` = $\mathcal{O}(m \cdot n)$
  
donde *n* es el número de contenedores (*N_BINS*) y *m* es el tamaño del vector (*v.size()*).
 
Sin embargo, pese a que ambas implementaciones son igual de válidas, la versión V2 presenta la ventaja de que al encontrar el intervalo al que pertenece un número, sale del bucle y por tanto reduce el número de iteraciones que va a realizar.

El bucle secuencial de la función de procesamiento en cuestión es el siguiente:
```cpp
for(int j = 0; j < N_BINS; j++) {
    if(intrv[j].pertenece(v[i])) {
        local_counter[j] += 1;
        break;
    }
}
```
Al utilizar *break*, evitamos realizar iteraciones innecesarias si ya se ha encontrado el intervalo al que pertenece el número. 

Destacar que esto supone un **tiempo de ejecución variable** dependiendo de donde se haya colocado el índice sesgado (**depende de *skewed_idx***, *explicado en el apartado de [Distribución Sesgada 90-10](#distribución-sesgada-90-10)*)

Como creemos que es interesante presentar ambas formas de abordar el problema hemos habilitado la variable global `USE_INTERVAL_COUNTER_V2` al inicio del *namespace* que permite cambiar entre si utilizar la versión inicial o la V2.


### Vector de histograma acumulado
A partir del vector de contadores podemos generar el histograma acumulado, esto lo realiza la función `get_cumul_histogram()` que integra *parallel_scan()*.

La función `parallel_scan()` parte de una base similar a la de *parallel_reduce()*, con la diferencia de que durante la fase de procesado final (*final-scan*), permite acumular los valores de cada subrango teniendo en cuenta los resultados parciales de los subrangos precedentes, obteniendo así el valor acumulado correspondiente a cada elemento del vector.

Los parámetros del *parallel_scan()* son los siguientes:
- **Rango inicial**: se implementa con un *blocked_range(0, N_BINS)*, esto es un rango de la cantidad de contenedores, que posteriormente se dividirá a su vez en subrangos.
- **Elemento neutro**: al estar trabajando con sumas, el valor de inicialización será el 0.
- **Función de procesamiento**: está conformada por un for que recorre el subrango recibido por parámetro, en cada iteración el valor del contador local `local_accumulator` (también recibido por parámetro) se verá incrementado con el contador del intervalo al que representa. En el caso de que sea la fase de *final-scan* se asignará dicho valor al vector final del histograma acumulado. Notar nuevamente que se utiliza [&] para indicar que accedemos a una variable externa al *parallel_scan()* (en este caso *cumul_histograms*).
- **Función de combinación**: realiza una simple suma de los resultados parciales, obteniendo así el valor del acumulador resultante de la combinación de ambos subrangos.

Finalmente al terminar la ejecución se devuelve el resultado final del script con el histograma acumulado en el vector `cumul_histogram`.

### Impresión de resultados
Adicionalmente, cuando se ha obtenido el histograma acumulado se imprimen por consola todos los pasos y valores relevantes como el mínimo, máximo, intervalos creados o el propio histograma acumulado obtenido. Esto viene condicionado por la variable `enable_prints` que llega como parámetro del script y que se activa/desactiva al llamar a la función *parallelHistograms::run(...)* desde el *main.cpp*.

## SequentialHistograms.cpp
Para poder disponer de un punto de referencia que nos permita interpretar el rendimiento de la ejecución paralela, se ha implementado un script `sequentialHistograms.cpp` que ejecuta de forma secuencial el mismo cálculo del histograma acumulado.

En el caso de la implementación secuencial, se sigue una lista de pasos similar a la paralela pero implementando la lógica secuencial mediante bucles iterativos for, las fases son:

1. Obtención del mínimo y máximo
   
2. Creación de intervalos
   
3. Comprobación de pertenencia, conteo y obtención del histograma acumulado
  
Notar que al no tener paralelización tampoco hay posibilidad de problemas de inconsistencia de valor de los contadores debido a la concurrencia, esto nos permite llevar a cabo las fases de conteo de muestras por intervalo y obtención del histograma acumulado en un mismo bucle.

## Main.cpp
En main.cpp se centraliza toda la gestión y ejecución de pruebas para poder comparar la ejecución paralela con la secuencial.

Podemos definir el main en 4 grandes bloques:
- Generación de números aleatorios
- Tests de rendimiento
- Obtención de límites
- Selección inteligente del método óptimo

### Estructuras y tipos de datos
Para poder trabajar con los resultados y las mediciones de los distintos tests realizados a lo largo del script se han implementado dos tipos de estructura (struct):

- `t_samples`: la primera representa una muestra y está compuesta por un string (std::string) con el nombre de la prueba, el valor testeado (int) y el tiempo de ejecución medido (en segundos, double).
   
- `t_samples_duo`: esencialmente es igual que *t_samples* con la única diferencia de que *t_samples_duo* está pensado para guardar dos tiempos de ejecución por muestra, estos son, el tiempo secuencial y el tiempo paralelo.

Estas estructuras conforman muestras independientes, por lo que para trabajar con todas las muestras de una ejecución entera se utilizarán vectores de muestras (`std::vector<t_samples>` o `std::vector<t_samples_duo>`, según corresponda).

### Control de ejecuciones
Para decidir cuál de los tests se ejecuta se ha habilitado en el *main()* de *main.cpp* una serie de booleanos que controlan la ejecución de cada uno. Basta con cambiar el valor a true del test a ejecutar.

<p align="center">
    <img src="img/main_selectors.PNG" width="70%"
</p>
 
Cada test cuenta con su propia configuración de parámetros relevantes, esto es, su propio valor de `N_BINS` y `SIZE`.

Por otro lado, algunos parámetros como los valores `MAX`, `MIN` o `THREAD_LIMIT` también se encuentran en esta cabecera, pues si bien están implicados en los tests estos no son objeto principal de estudio por lo que quedan fijados en segundo plano. En el caso de `THREADS_LIMIT` se ha establecido el límite de hilos a los disponibles en la máquina.

### Impresión
<!-- En cuanto a la impresión encontramos -->

#### Impacto de la impresión y parámetro enable_print
Durante las pruebas se apreció que la impresión de valores durante la ejecución del cálculo de los histogramas afectaba de forma directa a su tiempo de ejecución, para evitar que esto sea un factor condicionante que pueda alterar los resultados se ha dispuesto de un booleano `enable_print` que permite ejecutar dicho cálculo sin la impresión interna.

Su valor se establece durante la llamada desde el *main()* por lo que el interesado puede cambiarlo según le convenga.

#### Métodos de impresión y formato de los números
Para simplificar la visualización de resultados se ha limitado de forma global a 2 el número de dígitos, esto se encuentra establecido en la variable global `DEF_PRINTED_DIGITS`.

Para imprimir a lo largo del programa los distintos resultados de las pruebas se han implementado los siguientes métodos:

- `printTime()`: Imprime un tiempo pasado por parámetro con un formato específico, este es de los pocos puntos en donde se cambia el número de dígitos para la impresión, cuando termina vuelve a dejarlo como estaba.

- `printTimeTable()`: Se han definido dos métodos uno para la impresión de un vector de muestras simples (*t_samples*) y otro para muestras dobles (*t_samples_duo*). En esta se imprimen en formato de tabla los resultados obtenidos. Los nombres de las columnas se reciben en un vector de strings. Adicionalmente se ha implementado una gráfica que permite apreciar visualmente la magnitud de cada uno de los tiempos obtenidos tomando como referencia el valor máximo, además, en el caso de las muestras duales también se imprime en una columna adicional el ganador de cada una, esta impresión puede activarse/desactivarse con el parámetro booleano `print_graphics`.


<br>

### Generador aleatorio y distribuciones
Para poder realizar las distintas pruebas sobre los métodos del cálculo de los histogramas se requieren de vectores números reales. 

Para generar dichos vectores de forma pseudoaleatoria se ha implementado la función `random_input_gen()`. Dentro de esta se utilizan las funciones de la librería `random` de C++. En concreto, se utiliza el PRNG `std::mt19937` junto a la distribución uniforme de enteros y reales.

Podemos ajustar el tipo de vector que se generará en la función *random_input_gen()* a partir de parámetros como:
los valores máximos y mínimos que se generarán, la distribución (Distribution) que se utilizará, el número de intervalos (en el caso de la uniforme no aplica) y la cantidad de números a generar.

Además como una de los tests que nos interesa juega con la distribución sesgada de dichos números para estudiar el rendimiento, se han implementado dos distribuciones dentro de la misma función, para ello se ha definido globalmente el *enum* `Distributions`, donde encontramos `Distribution::UNIFORM` y `Distribution::SKEWED_9010`.


#### Distribución Uniforme

Para el caso de la distribución uniforme esta no tiene mucho misterio pues consiste en llamar de forma iterativa al generador usando la distribución `std::uniform_real_distribution` que genera los números reales contenidos dentro de los valores *min* y *max* especificados.

<p align="center">
    <img src="img/unif_prng_printON.PNG" width="75%">
    <br>
    <em><small>Figura 1. Impresión del generador de números pseudoaleatorios con distribución uniforme.</small></em>
</p>

Notar que a diferencia de la distribución uniforme de enteros (*std::uniform_int_distribution*) que genera un valor dentro del intervalo [min, max], la generación de números reales sobre la misma distribución (*std::uniform_real_distribution*) se comprende dentro del intervalo semiabierto [min, max).

#### Distribución Sesgada 90-10
Para poder comprobar el rendimiento de los métodos de cálculo al usar una distribución de números descompensada se ha implementado la distribución `SKEWED_9010`.

Esta distribución genera un vector donde la suma de todas las particiones (Bins) contienen el 10% de todos lo números **exceptuando** una de ellas que contiene el 90%. 

Esto es:
- 1 contenedor con el 90%
- El resto con el 10/(N_BINS-1) %

Es decir, siendo N_BINS=4 el número de contenedores, una ejecución podría generar (por ejemplo) un vector con la siguiente distribución (%):
```cpp
probabilities = {90, 10/3, 10/3, 10/3};
```
> [!IMPORTANT]
> <em><small>El nombre probabilities **no representa la probabilidad** de que un número generado esté en esa zona, pues es la distribucion real porcentual de números en ella, este nombre és un remanente de una implementación inicial que sí generaba números aleatorios con dicha probabilidad, pero se descartó por que no nos ofrecía unos resultados consistentes sobre las que realizar los experimentos, por lo que se cambió eventualmente por una distribución fija.</small></em>

<br>

Para aleatorizar aún más el vector, el intervalo que será sesgado se escoje aleatoriamente y se almacena su índice en la variable `skewed_idx`. 

Seguidamente se genera el vector de `probabilities` usando *skewed_idx* para situar la distribución del 90% dentro del contenedor escogido (así como el resto de porcentajes).

Para la generación de números en intervalos, primero se calcula el tamaño del intervalo, esto es: `interval_portion = (max - min) / N_BINS`

A partir de aqui, se genera un número real dentro de ese tamaño de intervalo (usando la distribución creada) y posteriormente se escala su valor al intervalo al que corresponde:

```cpp
// Distribución con tamaño de intervalo
std::uniform_real_distribution<double> uniform_real_dist(0, interval_portion);

// Generación y escalado del valor 
input[idx++] = min + (interval_portion * i) + uniform_real_dist(gen);
```
<br>

***Pérdida de precisión, compensado y comprobación final***<br>

Al calcular el número efectivo de muestras a generar en los contenedores del 10% puede ocurrir que obtengamos un número decimal de muestras, si se ignora, podemos terminar con un vector con menos muestras de las que se habían indicado, para compensar la pérdida de precisión durante la división, después de generar todos los números, se comprueba el tamaño del vector y se generan los números restantes para llegar al tamaño establecido.

Para ello, estas muestras se colocan todas en el contenedor sesgado (el que tiene índice *skewed_idx*). Si bien esto sesga aún más la muestra, nos asegura que el resto de contenedores seguirán estando igual de descompensados (o más) respecto al contenedor sesgado, que es lo que nos interesa.

En caso de haberse aplicado esta compensación se notificará por consola con el mensaje *"Generando N números adicionales para compensar el truncamiento"*.

Adicionalmente, tras la compensación, se calcula e imprime la distribución (%) final junto al vector de distribución inicial previsto, de esta forma podemos ver como queda finalmente (*ver figura 2*).
<p align="center">
    <img src="img/sk9010_comp.PNG" width="85%">
    <br>
    <em><small>Figura 2. Impresión por consola tras la compensación del generador.</small></em>
</p>

#### Control de la impresión del vector
Durante la generación de los números aleatorios este imprime por consola el vector generado, esto puede resultar interesante para observar el resultado producido sin embargo se vuelve poco cómodo al generar vectores muy grandes donde la propia impresión inunda la consola, para evitar esto se ha integrado el parámetro global `PRINT_ON_GENERATION` que permite desactivar la impresión del vector sin dejar de ver las otras fases del generador.

<p align="center">
    <img src="img/unif_prng_printOFF.PNG" width="75%">
    <br>
    <em><small>Figura 3. Impresión simplificada del generador.</small></em>
</p>


### Tests
Para estudiar como se comportan los scripts bajo diferentes condiciones se han realizado dos tests, el del cambio de distribución y el de la granularidad

#### Test 1: Impacto de la distribución de los datos sobre el rendimiento
La primera prueba se ha implementado en el método `input_data_distribution_test`, este ejecuta, a partir de los parámetros indicados (mínimo, máximo, SIZE, N_BINS...), dos generadores de números pseudoaleatorios, uno con la distribución uniforme (`UNIFORM`) y otro con la sesgada (`SKEWED_9010`) que coloca el 90% de los números en un solo contenedor (*ver apartado [Generador aleatorio y distribuciones](#generador-aleatorio-y-distribuciones)*).

Posteriormente ejecuta los métodos de cálculo del histograma acumulado, tanto el secuencial como el paralelo, a su vez, mide el tiempo de ejecución de estos y al finalizar imprime los resultados en consola.

<p align="center">
    <img src="img/test1_uniform_vs_skewed9010.PNG" width="85%">
    <br>
    <em><small>Figura 4. Resultados: Ejecución del test de variación de distribución, uniforme vs sesgada, REPS=1.</small></em>
</p>

Inicialmente se ejecutó el experimento con solo 1 repetición, debido a cómo se ha implementado el cálculo de los histogramas paralelos, este tarda un tiempo en terminar variable y poco consistente (en función de donde se encuentre el intervalo sesgado, más acerca de esto en el apartado de *[Conteo de muestras por intervalo](#conteo-de-muestras-por-intervalo)*). 

Para tener una visión más realista del tiempo que tarda de media, se ha implementado el parámetro REPS (de forma idéntica a como se encuentra integrada en el cálculo de los límites, *apartado [Estabilidad de los resultados](#estabilidad-de-los-resultados)*). Con esto se ejecuta REPS veces el experimento y se obtiene el promedio, en nuestro caso al realizar la ejecución con 15 repeticiones obtenemos el siguiente resultado:

<p align="center">
    <img src="img/test1_uniform_vs_skewed9010_POSTREPS.PNG" width="85%">
    <br>
    <em><small>Figura 5. Resultados: Ejecución del test de variación de distribución, uniforme vs sesgada, REPS=15.</small></em>
</p>

Vemos ahora que el tiempo paralelo tiene más coherencia pues está compensando el efecto de aleatoriedad del intervalo sesgado con la repetición del experimento.

En el caso del secuencial vemos que el tiempo de ejecución de la distribución sesgada tarda más del doble que la de la uniforme.

Por otro lado en la ejecución paralela los tiempos son casi idénticos, teorizamos que si bien la compensación ha solventado el tiempo disparado de la distribución uniforme, la similitud entre los tiempos de ambas distribuciones podría deberse a los costes asociados a la gestión del paralelismo (overhead).

En cuanto a qué implementación resulta más rápida para cada distribución, consideramos que no es un aspecto demasiado relevante en este experimento, dado que trabajamos con parámetros de pequeña magnitud (N_BINS = 4, SIZE = 50) que en principio favorecen la ejecución secuencial. Este aspecto sí será objeto de estudio más adelante.

Pese a trabajar con estos parámetros resulta interesante observar que bajo la distribución sesgada, los tiempos de ejecución secuencial y paralela son prácticamente idénticos.

#### Test 2: Granularidad en el paralelismo
El segundo test consiste en estudiar cómo se comporta el método paralelo del cálculo del histograma ante una variación del número de contenedores. Esta implementación se ha llevado a cabo dentro de la función `granularity_parallelism_test()`.

Cabe destacar que esta función pretende mostrar el impacto del aumento de los contenedores **sobre el paralelismo**, se compara consigo mismo, no con el secuencial, la comparación secuencial se realiza en el apartado de *[Límite 2 (extra): Test de variación del número de particiones](#límite-2-extra-test-de-variación-del-número-de-particiones)*

El test se compone de dos bloques básicos, el primero es la generación de un vector de números reales pseudoaleatorios mediante la función *random_input_gen* siguiendo una distribución uniforme.

Una vez obtenido el vector de números, el segundo bloque ejecuta en un *for* el script de *parallelHistograms* cambiando el número de contenedores (N_BINS) en cada iteración, este vector de N_BINS se recibe por parámetro y se define en el *main()* previamente a la llamada de esta función.

De forma análoga al test 1, se ha implementado la variable REPS y se ha ajustado a un valor de 15 repeticiones, el resultado obtenido es el siguiente:

<p align="center">
    <img src="img/test2_granularity_on_parallelism.PNG" width="75%">
    <br>
    <em><small>Figura 6. Resultados: Impacto de la granularidad sobre el paralelismo, REPS=15.</small></em>
</p>

Primero de todo, hay que entender el contexto del experimento, el vector sobre el cual se ha realizado tiene un tamaño pequeño de unos 50 elementos (SIZE = 50).

Vemos como para este tamaño de vector se genera un punto óptimo de granularización entorno a 8 contenedores, trabajando eficientemente dentro del rango de los 8 contenedores hasta los 32-100 contenedores, por debajo y por encima de este rango el tiempo de ejecución deja de ser óptimo. 

Para el caso de los 4 contenedores, vemos como el tiempo es más del doble respecto al punto óptimo, teorizamos que esto es debido a que al tener menos contenedores estamos paralelizando menos y por tanto desaprovechando la capacidad potencial de paralelización (en los puntos de *parallelHistograms.cpp* en donde se paraleliza en función de los intervalos).

En el caso de los valores superiores (>100 Bins), se cree que el incremento del tiempo de ejecución puede deberse a un tema de intentar paralelizar en demasiados contenedores un vector de sólo 50 elementos, con lo que eso conlleva. Es decir, añadir muchos contenedores provoca un aumento de la carga en la gestión de estos, cuando hay muchos más contenedores que elementos en el vector, el coste de gestión llega a ser contraproducente deteriorando el rendimiento e incrementando el tiempo de ejecución. Un ejemplo en nuestra implementación es el coste asociado a tener que comprobar la pertenencia de un número a un intervalo, esto se lleva a cabo en *interval_counters* (en *parallelHistograms.cpp*) y es un ejemplo del coste que puede suponer tener muchos más contenedores que elementos en el vector.
   
### Obtención de límites
Para disponer de una forma de determinar qué método de cálculo de histograma ejecutar, conviene estudiar los puntos en los que una ejecución secuencial deja de ser óptima. En nuestro caso esto se ha estudiado con la variación del tamaño y adicionalmente con la variación de las particiones.

#### Límite 1: Test de variación del tamaño de los datos
La búsqueda del límite resultante al incrementar el tamaño de los datos se ha implementado en `input_size_variation_test()`

Dentro de este se ejecutan tanto el método secuencial como el paralelo para distintos tamaños de vector, cada iteración se realiza con un tamaño distinto y se mide y almacenan los tiempos de ejecución. Los tamaños de vector que se probarán son los indicados en la llamada al método desde el *main()* y se identifican como el vector SIZE.

Posteriormente se imprime por consola mediante *printTimeTable()*

<p align="center">
    <img src="img/input_data_size_variation_N_BINS=4.PNG" width="75%">
    <br>
    <em><small>Figura 7. Resultados: test de variación de tamaño.</small></em>
</p>

Si analizamos los resultados vemos que a partir de los 1000 números la ejecución secuencial deja de ser óptima (con N_BINS = 4; *ver apartado [Consideraciones](#consideraciones)*), por lo que podemos establecer intuitivamente en **1000** el **límite de tamaño máximo del vector** para una ejecución secuencial.

#### Límite 2 (extra): Test de variación del número de particiones 
Adicionalmente al test de variación de tamaño se ha decidido implementar un test de variación del número de intervalos para observar cómo se comporta y obtener a su vez el límite de umbral de N_BINS óptimo.

La implementación se ha realizado dentro del método `N_BINS _variation_test` este se llama desde el main() y recibe el vector de N_BINS con los valores a probar.

El proceso interno és idéntico al del método *input_data_variation_test()* pero trabajando sobre el vector N_BINS, en lugar de sobre SIZE.

<p align="center">
    <img src="img/N_BINS_variation_test_SIZE=50.PNG" width="75%">
    <br>
    <em><small>Figura 8. Resultados: test de variación del número de intervalos.</small></em>
</p>

Nuevamente si analizamos los resultados vemos que a partir de los 100 contenedores la ejecución secuencial deja de ser óptima (con SIZE = 50; *ver apartado [Consideraciones](#consideraciones)*), por lo que podemos establecer intuitivamente en **100** el **límite de contenedores máximo** para una ejecución secuencial.

#### Estabilidad de los resultados
Durante la ejecución de los tests de variación se ha detectado cómo varias ejecuciones pueden dar un límite distinto. 

Un ejemplo son las siguientes imágenes, ambas corresponden al resultado de la ejecución del test de variación de tamaño; uno podria pensar que al cambiar de escala los resultados se seguirán manteniendo sin embargo vemos como no es así.

<p align="center">
    <img src="img/res_size2.PNG" width="75%">
    <br>
    <img src="img/res_size1.PNG" width="75%">
    <br>
    <em><small>Figura 9. Resultados: Ejecuciones del mismo test de variación de tamaño con contexto idéntico.</small></em>
</p>

Vemos que en la primera ejecución se genera un claro límite al cambiar de escala que nos da a entender que la ejecución secuencial es óptima hasta una magnitud de 10^3. No obstante una seguna ejecución del mismo test lo contradice.

Identificamos dos motivos (entre otros):
- **Causas externas**: otros procesos usando los recursos pueden ralentizar los procesos de gestión de la paralelización, entre ellos por ejemplo, lanzar dos ejecuciones una detrás de otra.
- **Poco margen**: Al estar trabajando con escalas de tiempo pequeñas (ms) cualquier factor externo que use la CPU en ese momento puede causar que los resultados sean distintos, incluso intercalados.
  
Para reducir la sensibilidad y aumentar la fiabilidad de la medición se ha decidido implementar un parámetro `REPS` que permite ejecutar un mismo experimento una cantidad determinada de veces y luego hacer el promedio.

En nuestro caso tanto en el test de variación de tamaño como en el de variación de intervalos, realizar 5 repeticiones de cada test (REPS = 5) ha solventado en gran medida estas discrepancias, aún así, no permite afirmar un resultado consistente el 100% de las veces.

#### Consideraciones
A raíz de introducir adicionalmente un estudio de variación del número de intervalos (*N_bins_variation_test()*) se apreció como cambiar la configuración de entrada cambiaba los resultados.

Ejecutar el test de variación de número de intervalos con SIZE=100 no es igual a ejecutarlo con SIZE=1000. Lo mismo sucede a la inversa para el test de variación de tamaño y el valor de N_BINS.

<p align="center">
    <img src="img/N_BINS_variation_test_SIZE=100.PNG" width="75%">
    <br>
    <em><small>Figura 10. Resultados: test de variación del número de intervalos, SIZE=100.</small></em>
</p>

<p align="center">
    <img src="img/N_BINS_variation_test_SIZE=1000.PNG" width="75%">
    <br>
    <em><small>Figura 11. Resultados: test de variación del número de intervalos, SIZE=1000.</small></em>
</p>

Esto deja ver una clara interdependencia entre los límites de tamaño y número de intervalos que en nuestra práctica se han presentado como independientes.

Si en lugar de considerar la partición en contenedores y la cantidad de números a procesar en el vector como factores independientes, los observamos desde el prisma general de la carga de trabajo, se entiende que la paralelización resulta más ventajosa cuanto mayor es la cantidad de trabajo a realizar, siempre que esta compense los costes de gestión de la ejecución paralela. En el contexto de esta práctica, esto se traduce en disponer de un elevado número de contenedores, de una gran cantidad de muestras o de una combinación de ambos factores.

Refuerza además la idea de que el contexto de ejecución determinará mucho mejor el método de cálculo más óptimo que un simple límite fijo aplicado indiscriminadamente. 

Una posible mejora sería la de obtener los límites de umbral ejecutando una combinación de cada tamaño de vector con cada cantidad de intervalos, pero eso supone realizar ***n · m*** ejecuciones donde ***n*** es el número de tamaños y ***m*** el número de contenedores a probar, a su vez tendríamos ***n · m*** umbrales óptimos que habría que tratar dentro de un vector, uno para cada configuración. A mayor ***n*** y ***m***, mayor precisión.

Con este supuesto método incrementaríamos la precisión en la selección del método óptimo pero también incrementaríamos el coste de experimentación para obtener los límites.

<br>

#### Extracción de los límites
Una vez los métodos de variación de tamaño de muestra y cantidad de intervalos terminan, retornan un vector con muestras de tipo `t_sample_duo`.

Como hemos visto en el apartado anterior, si bien podemos sacar conclusiones generales acerca de los puntos óptimos donde es más conveniente ejecutar secuencialmente, no podemos afirmar que sea así el 100% de las veces.

En nuestro contexto (y máquina específica) los tests de variación dejan ver de forma recurrente un punto límite para una ejecución secuencial, estos son:
- **Tamaño límite de vector (SIZE)** = 1000
- **Cantidad límite de intervalos/particiones** = 100

Dentro del script estos dos parámetros se encuentran definidos de forma global en un struct anónimo llamado ***optimal_thresholds*** y toman el nombre de `SEQ_SIZE_LIMIT_MAGNITUDE` y `SEQ_BINS_LIMIT_MAGNITUDE` respectivamente.

Adicionalmente se ha implementado el método `get_optimal_limit()`, este método interpreta un vector de muestras `t_sample_duo` y determina el punto óptimo en base a esas ejecuciones. Posteriormente en el *main()* asignamos estos valores a las variables globales de *optimal_thresholds*.

Esto es opcional por lo que se puede escoger si tomar como referencia los valores predeterminados o si por otro lado se prefiere ejecutar los tests de variación y estudiar los límites actualizados. Para ello encontramos la constante `USE_HARDCODED_LIMITS` dentro del *main()*. 

Adicionalmente en el *main()* encontramos la variable `PREFER_PARALLEL_EXEC`, esta permite al método *get_optimal_limit()* decidir qué ejecutar en casos de alternancia comos los observados en la figura 9 del apartado de *[Estabilidad de los resultados](#estabilidad-de-los-resultados)*.
<br>

### Selector del método óptimo para el cálculo del histograma acumulado
Para poder aprovechar los puntos de mejor desempeño de los scripts secuencial y paralelo se ha implementado la función
`optimal_cumulativeHistogram()`. Esta función determina a partir de un vector de entrada y un número de intervalos (N_BINS) el tipo de ejecución que resultará más eficiente en términos de tiempo de ejecución. Para ello toma como referencia los ya mencionados valores de umbral de *optimal_thresholds*.

#### Generador de configuraciones
La función *optimal_cumulativeHistogram()* está pensada para funcionar a partir de los datos que el interesado le proporcione. Para mostrar el funcionamiento en diferentes contextos hemos implementado (en el *main*) un generador de configuraciones previamente a la llamada a *optimal_cumulativeHistogram()*.

El generador de configuraciones en si no es un método sino que se ha usado una serie de distribuciones que junto al *randomizador* (`std::mt19937 gen(...)`) permiten decidir el tamaño del vector y el número de intervalos (N_BINS) que tendrá el experimento. 

Se han implementado dos distribuciones para cada versión, una de ellas proporciona el número de intervalos (`dist_bins_` `seq/par`) y la otra el tamaño del vector (`dist_size_` `seq/par`) .

Notar que el criterio de selección de la ejecución paralela dentro de *optimal_cumulativeHistogram()* es:
``` 
if(exceeded_size_limit || exceeded_bins_limit) {
    cumul_histogram = parallelHistograms::run(...);
}
```

Por lo que basta que se supere cualquiera de los dos umbrales para que el programa decida ejecutar la versión paralela del histograma acumulativo, esto se refleja a la hora de generar situaciones, donde la generación de una situación óptima para la versión secuencial se daba en una proporción mucho menor (la mayoría de veces se superaba uno de los umbrales). Por ello se ha ajustado (un poco a ojo de buen cubero) una distribución llamada *skewed_coin_flip* que equilibra y da más posibilidades a la ejecución secuencial. Esto resulta aceptable ya que el fin de esto es únicamente mostrar como se desenvuelve *optimal_cumulativeHistogram()*.


## Acerca de la IA
Tanto la documentación (*.md*) como todos los scripts *.cpp* de esta práctica han sido **escritos y programados a mano**
(incluidos comentarios), el uso de la IA reside única y exclusivamente en la consulta de las funcionalidades y ámbitos de aplicación de las librerías y funciones usadas, al igual que se haría en una búsqueda en Google.

Algunas consultas son:
- "Cómo puedo generar un número aleatorio entero en C++?",
- "Explica la sintaxis y los pasos que se llevan a cabo internamente durante las iteraciones de la función parallel_scan()"

o bien:

- "Qué diferencia hay del concepto de la granularidad obtenida del incremento del máximo del rango frente al del parámetro grainsize en un blocked_range?"
  
entre otras.

**En ningún caso se ha utilizado para obtener la solución total de la práctica.**



<!-- La arquitectura consta de 6 contenedores: 1 contenedor proxy y 5 contenedores de servicio, entre los que habrá un líder y 4 workers.

Para garantizar un sistema de liderazgo resistente se ha optado por ZooKeeper, que mantiene un árbol de nodos (znodes). Cada servidor actúa como host de ZooKeeper y representa a su vez un znodo dentro de dicho árbol, disponiendo así de un identificador. La política de elección del líder consiste en asignar este cargo al nodo con menor identificador.

Para ello, cada contenedor Docker ejecuta un servicio de ZooKeeper junto con un script de Python que se conecta a él mediante `KazooClient` y crea el znodo correspondiente.

Para la comunicación entre contenedores utilizamos la líbreria Flask la cual permite implementar una API HTTP.

Cuando un contenedor se activa, se inicia por una parte el servidor ZooKeeper y por otra un script `main.py`.

Dentro de `main.py` realizamos las siguientes funciones:
- Conexión al servidor ZooKeeper del propio contenedor.
- Creación del znodo que representa el contenedor dentro del árbol.
- Gestión de la autodestrucción.
- Reasignación de un nuevo líder.
- Inicialización del servidor Flask mediante un segundo hilo, ejecutando `server.py`, que permite atender y delegar peticiones.

En conclusión, un contenedor del sistema (exceptuando el proxy) es en última instancia:
1. Host Zookeeper
2. Cliente Zookeeper (KAZOO)
3. Cliente/Servidor Flask (HTTP)

## Autodestrucción del líder
El líder tendrá un tiempo de vida aleatorio, tras este tiempo el líder se autodestruirá. En el archivo *main.py* encontramos dos parámetros configurables, `LEADER_LIFETIME` y `DEVIATION_RANGE`, que permiten establecer el tiempo de vida base y el margen de variación de dicho tiempo, respectivamente.

Para simular mejor un sistema distribuido y las consecuencias del fallo de un servidor integrante, la autodestrucción no sólo se aplica a nivel de znodo sino que se apaga el contenedor entero. Esto implica que cuando se pierde un contenedor, se pierde un host de ZooKeeper, se pierde el znodo que lo representa y se pierde por consecuencia el servicio que este nodo pudiera dar a la calculadora.

## Proxy
La autodestrucción de los líderes presenta la problemática de que deja al cliente sin una dirección de acceso clara a la que enviar las peticiones. Como el sistema distribuido debe ser completamente transparente para el cliente, este no tiene por qué saber a que dirección enviar las peticiones.

Para solventar este problema, se ha implementado un 6to contenedor que precisamente se encarga de actuar como interconexión entre el cliente y el líder de ese momento. Para ello se ha implementado en Python un script que recibe las peticiones y las reenvía al líder mediante HTTP usando Flask.

Dentro del árbol de nodos encontramos dos znodos troncales, uno es `/eleccion` que actua como un contenedor de los znodos que conforman los 5 servidores y otro es el znodo  `/leader` donde se almacena la dirección del líder actual.

El proxy no participa en la gestión del árbol de znodos que dan servicio y no puede modificarlo, sin embargo puede consultarlo, adoptando un rol de observador (*watcher*).

Cuando un candidato es proclamado líder, este actualiza el znodo `/leader` con su dirección. El proxy, como buen *watcher*, implementa una detección de cambio de líder mediante un *@DataWatch* sobre el znodo `/leader`, cuando este sufre cambios el proxy lee la dirección almacenada en dicho nodo y le redirecciona las peticiones entrantes.

Adicionalmente se ha implementado dentro del proxy el registro de métricas, esto se debe principalmente a dos motivos:
- El cliente no debería asumir el trabajo de recolección de métricas.
- Los servidores pueden no registrar correctamente los datos si se autodestruyen en momentos concretos. Como la autodestrucción se produce aleatoriamente no sería realista registrar las peticiones fallidas antes de apagarse, pues se pierde el realismo de un apagado repentino.

Como todo pasa por el proxy, se considera este el mejor punto desde donde registrar las métricas sobre las peticiones. Cabe mencionar que esto introduce un punto crítico ante fallos, posteriormente se expone en el apartado de **Limitaciones y consideraciones**.

## Logger y Métricas
Para poder realizar un seguimiento de lo que está sucediendo durante todo el proceso, se ha implementado un logger. Debido a que estamos tratando con varios contenedores, si bien existe la opción de tener un log independiente para cada contenedor, se considera que tenerlo todo junto y sintetizado facilita el seguimiento, por ello cada script del servidor tiene su propio logger y escribe sus mensajes en la salida estándar (stdout) del proceso. Usamos la herramienta de logs de Docker para imprimirlos en consola y registrarlos en un archivo. 

Podemos visualizarlo mediante el siguiente comando: 
```docker compose logs -f --tail=0 --no-color | Select-String -CaseSensitive "MAIN|PROXY|CALC|#" | Tee-Object calculadora.log -Append ```

Este comando imprime el log a partir del momento en que se ejecuta (`--tail=0`), filtrando los mensajes del servidor identificados por la etiqueta inicial *[MAIN/PROXY/CALC/#]*, y escribe el registro en un archivo llamado *calculadora.log*. Finalmente encontramos el parámetro `-Append` que permite añadir el registro al archivo existente, si lo hay, en lugar de sobreescribirlo en cada ejecución.

Adicionalmente, mediante el comando `docker compose logs -f`, podemos consultar los mensajes de estado generados por ZooKeeper y Kazoo, que permiten observar el funcionamiento interno del proceso de elección de líder interno de ZooKeeper, así como la gestión de conexiones y reconexiones realizada por Kazoo.

Por defecto, en cada iteración los nodos *worker* comprueban si sigue habiendo líder, esto se imprime de la forma `Nodo n: Soy Worker`. Al ejecutarse cada poco tiempo puede enturbiar la salida, para ello se ha introducido la variable `PRINT_CONSTANT_NODE_ROLE` en la parte superior de *main.py* que permite desactivarlo.

Adicionalmente y con el fin de poder observar como rinde el sistema para cada petición se registra su estado (atendida, fallida), el tiempo desde que llega hasta que se responde y qué líder lo atiende.

Finalmente, a partir de los datos brutos, se sintetiza y se obtiene:
- Tiempo de respuesta
  - Media
  - Mediana
  - Percentil 95
  - Percentil 99 
- Cantidad de peticiones atendidas
- Cantidad de peticiones fallidas
- Cantidad de peticiones totales (recibidas por el proxy)
- Historial de líderes
- Distribución de la cantidad de peticiones atendidas por cada uno de los líderes proclamados hasta el momento

Si bien las métricas se implementan e imprimen en el proxy, la orden de inicialización y reseteo de las mismas las proporciona el propio experimento. Esto introduce una limitación mencionada en el apartado de **Limitaciones y consideraciones**. Las ordenes se implementan mediante los endpoints `/api/v1/metrics` y `/api/v1/reset_metrics` de la API proporcionada por el servidor Flask del proxy.

En el script *client.py* las métricas se reinician al abrirse la ventana de la calculadora y se imprimen al cerrarla. Por otro lado en el caso de *threaded_clients.py* se imprimen al finalizar y se reinician de forma opcional al iniciar el mismo experimento, esto puede configurarse mediante la variable `RESTART_METRICS_ON_EXECUTION` ubicada en la parte superior. Esto puede ser interesante si se quiere tener unas métricas acumulativas realizando el experimento bajo distintas condiciones.

## Server.py y rol líder/worker
El script de server.py usa un servidor Flask para implementar unos endpoints que permiten la comunicación entre los contenedores mediante HTTP.

El líder recibe las peticiones, las asigna aleatoriamente a un nodo *worker* y las devuelve al cliente (pasando por el proxy). En la parte superior del script encontramos el flag `EXCLUDE_LEADER_FROM_WORKING`, este permite decidir si el líder también puede escogerse a si mismo para realizar la operación.

El proxy se comunica con el *leader* mediante el endpoint `/api/v1/calc`, mientras que la comunicación entre *leader* y *worker* se realiza mediante el endpoint `/internal/worker_calc`.

<!-- # Client side -->
<!-- ## Client.py
El script del cliente permite al usuario probar la calculadora mediante una interfaz desplegada en una ventana flotante.
La ventana cuenta con las operaciones de `add, sub, mult, div, mean, std, sqrt y rst` y un historial de operaciones que muestra de forma reducida la respuesta del servidor tras mandarle una operación. En la consola desde donde ejecutamos el script podemos ver mejor la comunicación entre cliente y servidor.

## Threaded_clients.py
Este script ejecuta el lanzamiento de *N* hilos donde cada hilo representa un cliente, este cliente a su vez se dedica a realizar peticiones al servidor mediante la generación aleatoria de instrucciones.
Esto permite testear a baja escala como gestiona el servidor la atención de múltiples clientes concurrentes.
La duración del experimento y el número de clientes es completamente ajustable desde el propio script.

# Limitaciones y consideraciones
1. El hecho de que sólo se disponga de un contenedor proxy introduce un claro punto crítico ante fallos, esto deriva en los siguientes problemas
- Si el proxy cae, el cliente y el servicio de calculadora queda incomunicado.
- Si el proxy cae, las métricas dejan de registrarse

Esto podría solventarse mediante el añadido de más contenedores proxy, si bien esto podría parecer redundante, la realidad es que sería una forma de asegurar con más garantías que los puntos anteriores no sucedan. Tener varios proxys implicaría a su vez implementar un sistema de memoria compartida tanto para el redireccionamiento como para las métricas por lo que introduce mayor complejidad al sistema.

2. Actualmente las peticiones que se envian durante la transición entre la caída de un líder y el establecimiento de uno nuevo, se pierden. Podría implementarse una cola en el proxy que permita garantizar que todas las peticiones se atienden, si bien esto implicaría que el tiempo de respuesta de algunas peticiones fuera muy alto, se garantizaría el atender a la mayoría de las peticiones que actualmente quedan como fallidas.

3. Para poder imprimir las métricas se necesita conocer cuando se ha terminado el experimento, en threaded_clients.py avisamos al proxy cuando se ha terminado el experimento y en client.py esto se avisa al cerrar la ventana flotante con la interfaz. Sin embargo un cliente real no tendría por qué avisar, esto implicaría introducir mecanismos por parte del servidor para poder llevar a cabo el registro de forma completamente autónoma.

4. A diferencia de prácticas anteriores y como no es el objetivo de la práctica, se ha prescindido de la gestión del acumulador por parte del servidor, de forma que este se almacena en el cliente.

5. La implementación de las peticiones mediante HTTP devuelve un json con un campo asociado llamado ok el cual indica si la operación es correcta o no. Los códigos de HTTP solo se han usado para comunicar desde el líder al proxy que ha habido algún tipo de problema. Podría implementarse un uso más extendido y correcto de los códigos de respuesta HTTP.
   
6. A tener en cuenta: Una vez lanzados los contenedores hay que esperar unos segundos a que terminen de arrancar antes de conectar cualquier cliente, de lo contrario estos responderán con un fallo indicando que no encuentran el servidor.
   
Adicionalmente, cabe destacar la existencia de un posible cuello de botella en la arquitectura del sistema, dado que todas las peticiones destinadas a cualquiera de los cuatro nodos *worker* deben pasar necesariamente por un único proxy y, posteriormente, por un único nodo líder encargado de distribuirlas.

Teniendo en cuenta el bajo coste computacional de las operaciones matemáticas implementadas, es razonable plantear la hipótesis de que, bajo gran carga, el líder pueda alcanzar su capacidad máxima de recepción y delegación de peticiones antes de que los *workers* saturen su capacidad de procesamiento. En consecuencia, el rendimiento global podría quedar limitado por la capacidad del líder, impidiendo aprovechar completamente el paralelismo ofrecido por los cuatro *workers*. -->

<!-- 
El client envia la petició a la direcció de localhost i al port 5000 de l'equip real
El motor de docker estableix un pont entre el port 5000 de l'equip i el port 5000 del contenidor
 -->

