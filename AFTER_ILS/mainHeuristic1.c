#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define _ISOC99_SOURCE
#include <math.h>

#include "parser.h"
#include "graph.h"
#include "yen.h"
#include "prefixTree.h"
#include "list.h"
#include "array.h"
#include "simulation.h"
#include "memory.h"
#include "heuristics.h"
#include "dijkstra.h"

#include <time.h>

int main(int argc, char ** argv) {

	int * currentSrc, * currentDst, * randSrc, * randDst;
	int i, j,f, numberOfPairs, run;
	t_graph * graph;
	t_list * pathList;
	t_list * src, * dst;
	t_prefixTreeNode * path;
	t_array * nodePairs;
	t_array * currentPaths , * currentPaths1,* currentPaths2, * currentPathsAux1, * currentPathsAux2, * currentPathsPerturba1, * currentPathsPerturba2, * bestPaths1, * bestPaths2 ;
	float  bestCost, currentCost, pertCost, bestTime;
	int numberOfPathsPerFlow = 500; // S = conjunto de soluções para cada fluxo
    clock_t t; //variável para armazenar tempo
    t_return * r, * rf;
    
	FILE *arq;
	
	
	
    
    /* s = FxP
       s = nodePairs
       F = numberOfPairs
       P = currentPaths1[F] e currentPaths2[F]
    
     
     s = F1    | currentPaths1 currentPaths2 |
         F2    | currentPaths1 currentPaths2 |
     
     
     */
    
	if (argc != 2 && argc != 3) {

		fprintf(stderr, "Use:\n%s <input>\nor\n", argv[0]);
		fprintf(stderr, "%s <input> <npathsPerFlow>\n", argv[0]);
		exit(1);
	}

	if (argc == 3) {

		numberOfPathsPerFlow = atoi(argv[2]);
	}

	graph = parserParse(argv[1], & src, & dst);
    graphPrint(graph);

	/*
	 * Compute paths and place them in an array.
	 * Each array entry corresponds to a pair of
	 * source and destination. Each entry is a 
	 * handler for a list containing the paths.
	 */
	nodePairs = arrayNew(listLength(src)); // Vetor que armazenar todos caminhos do conjunto de soluções em cada fluxo
	
	i = 0;
	listBegin(src);
	listBegin(dst);
	MALLOC(randSrc, sizeof(int));
	MALLOC(randDst, sizeof(int));
	srand(time(NULL));
	* randDst = rand()%100;
	while(1) { // Gera o conjunto de soluções S para cada Fluxo
		
		//currentSrc = listCurrent(src); // lista de fonte do arquivo
		* randSrc = rand()%100;
		currentSrc = randSrc; //Fonte Aleatória
		//currentDst = listCurrent(dst); //lista de destino do arquivo
		currentDst = randDst;// Destino Aleatório
		pathList = yen(graph, * currentSrc, * currentDst, numberOfPathsPerFlow); // gera a lista de todos os caminhos para cada fluxos, ordenado por menores caminhos
		arraySet(nodePairs, i, pathList); // atribui os caminhos ao fluxo
		
        printf("%d paths were generated between nodes %d and %d:\n\n", listLength(pathList), * currentSrc, * currentDst);
       // for (path = listBegin(pathList); path; path = listNext(pathList)) prefixTreePrint(path); //imprime os caminhos gerados para cada fluxos
        
        if(listLength(pathList)==0){
			 //fprintf(arq, "0	0	0	0\n");
			 //fclose(arq);
			 return(0);
			 
			}
		i++;
		if (listNext(src) == NULL) break ;
		listNext(dst);
	}

	numberOfPairs = i; // F = quantidade de fluxos
	//printf("number of pair: %d\n", i);
	//fprintf(arq, "it	custo	vazao	tempo\n");
    
	/*
	 * Now comes the expensive part: we generate all combinations 
	 * of paths and simulate them, storing the best combination as
	 * we go.
	 */
	bestCost = INFINITY;
	bestPaths1 = arrayNew(numberOfPairs); // historico    s11 s21
    bestPaths2 = arrayNew(numberOfPairs); // historico    s12 s22
    
   /*
      historico = s11 s12
                  s21 s22
    */
	currentPaths = arrayNew(numberOfPairs*2); // s atual s11 s21
    
    currentPaths1 = arrayNew(numberOfPairs); // s atual s11 s21
    currentPaths2 = arrayNew(numberOfPairs); // s atual s12 s22
    
    currentPathsAux1 = arrayNew(numberOfPairs); // s atual s11 s21
    currentPathsAux2 = arrayNew(numberOfPairs); // s atual s12 s22

    currentPathsPerturba1 = arrayNew(numberOfPairs); // s atual s11 s21
    currentPathsPerturba2 = arrayNew(numberOfPairs); // s atual s12 s22

    /*
     s = s11 s12
         s21 s22
     */
    
    t = clock(); //armazena tempo
    
   
	for (i = 0; i < numberOfPairs; i++) { // atribui a solução inicial em s0

		
        path = listBegin(arrayGet(nodePairs, i)); // escolhe o caminho mais curto - primeiro
		
        /*path = listNext(arrayGet(nodePairs, i));
        path = listNext(arrayGet(nodePairs, i));
        path = listNext(arrayGet(nodePairs, i));
        path = listNext(arrayGet(nodePairs, i));
        path = listNext(arrayGet(nodePairs, i));
        */
        arraySet(currentPaths1, i, prefixTreePath(path));
        arraySet(currentPathsAux1, i, prefixTreePath(path));
        arraySet(currentPathsPerturba1, i, prefixTreePath(path));
        arraySet(bestPaths1, i, prefixTreePath(path));
        prefixTreePrint(path);
        path = listNext(arrayGet(nodePairs, i));
        arraySet(currentPaths2, i, prefixTreePath(path));
        arraySet(currentPathsAux2, i, prefixTreePath(path));
        arraySet(currentPathsPerturba2, i, prefixTreePath(path));
        arraySet(bestPaths2, i, prefixTreePath(path));
		prefixTreePrint(path);
	}
    
    for (i = 0; i < numberOfPairs; i++) { // Unir os caminhos para simular
        
       arraySet(currentPaths, i, arrayGet(currentPaths1, i));
       arraySet(currentPaths, i+numberOfPairs, arrayGet(currentPaths2, i));
    }
    
	MALLOC(r, sizeof(t_return));
	MALLOC(rf, sizeof(t_return));
    r = simulationSimulate(graph, currentPaths); //função objetivo
    bestCost = r->meanInterval;
    bestTime = ((float)clock() - t)/((CLOCKS_PER_SEC/1000));
    rf=r; // melhor fluxo retornado
    printf(" Busca Local (s0)  Cost = %.2f\n", bestCost);
    
    /*for (i = 0; i < arrayLength(rf->flow); i++) {
		printf("Fluxo %d: %d %d %d \n", i, (int) arrayGet(rf->flow,i), (int) arrayGet(rf->time,i), (int) arrayGet(rf->delivery,i));
	}
     */
	char arq_name[10];
        sprintf(arq_name,"exEvolucao/F_%d_%d",graphSize(graph),listLength(src));
        arq = fopen(arq_name, "a+");
	//fprintf(arq,"%lu	", (unsigned long)bestCost);
//	fprintf(arq,"------------------\n");
	  fprintf(arq,"*	%lu	%lu\n", (unsigned long)bestCost, (unsigned long)bestTime);
	////// Disjunto
	// fclose(arq);
	// return(0);
	 
	 /////
	 
        for (i = 0; i < numberOfPairs; i++) { // BuscaLocal(s0) - para cada Fluxo F
           
            int best =0;
            path = listNext(arrayGet(nodePairs, i)); // newPath(i);
           // prefixTreePrint(path);
            
            if (path == NULL) {
                
                if (i == numberOfPairs - 1) {
                    run = 0;
                    break ;
                }
                
            }
            
            arraySet(currentPathsAux1, i, prefixTreePath(path));
            

            for (f = 0; f < numberOfPairs; f++) { // Unir os caminhos para simular
                
                arraySet(currentPaths, i, arrayGet(currentPathsAux1, i));
                arraySet(currentPaths, i+numberOfPairs, arrayGet(currentPaths2, i));
            }
            r = simulationSimulate(graph, currentPaths); //função objetivo
            currentCost = r->meanInterval;
           // printf(" Busca Local (s1) F%d currentCost = %.2f\n", i, currentCost);
            bestTime = ((float)clock() - t)/((CLOCKS_PER_SEC/1000));
            if (currentCost <bestCost) {
                
                bestCost = currentCost;
                best=1;
             //    printf(" Melhorou \n");
                
            }
        
            arraySet(currentPathsAux2, i, prefixTreePath(path));
        
    
            for (f = 0; f < numberOfPairs; f++) { // Unir os caminhos para simular
                
                arraySet(currentPaths, i, arrayGet(currentPaths1, i));
                arraySet(currentPaths, i+numberOfPairs, arrayGet(currentPathsAux2, i));
            }
            
            r = simulationSimulate(graph, currentPaths); //função objetivo
			currentCost = r->meanInterval;
			
           
          // printf(" Busca Local (s2) F%d currentCost = %.2f\n", i, currentCost);
            
            if (currentCost < bestCost) {
            
                bestCost = currentCost;
                best=2;
           //     printf(" Melhorou \n");
            
            }
            
            if(best==1){
                    
                //printf(" BestCost = %.2f\n", bestCost);
                
                printf("Tempo de execucao: %lf \n", ((double)clock() - t)/((CLOCKS_PER_SEC/1000))); //conversão para double
				
				arraySet(bestPaths1, i, arrayGet(currentPathsAux1, i));
                arraySet(bestPaths2, i, arrayGet(currentPaths2, i));
                arraySet(currentPaths1, i, arrayGet(currentPathsAux1, i));
                
            }
            if(best==2){
                     
               // printf(" BestCost = %.2f\n", bestCost);
                
                printf("Tempo de execucao: %lf \n", ((double)clock() - t)/((CLOCKS_PER_SEC/1000))); //conversão para double
				
                arraySet(bestPaths1, i, arrayGet(currentPaths1, i));
                arraySet(bestPaths2, i, arrayGet(currentPathsAux2, i));
                arraySet(currentPaths2, i, arrayGet(currentPathsAux2, i));
                
            }
            

            
        }
        
        fprintf(arq,"**	%lu	%lu\n",(unsigned long)bestCost, ((unsigned long)bestTime)); 
                    
    
   
    
    int tentativas=0, iteracao =0;
    while (tentativas<100){
        /* s' = Perturbacao (s, historico);
           s''= BuscaLocal(s');
           s = CriterioAceitacao(s,s'',historico)
         */
        
        if (((double)clock() - t)/((CLOCKS_PER_SEC/1000)) > 100000.00) break;		
       
       
        //PERTURBACAO
        /*
         Perturbação
         
         para cada fluxo F
         j = rand(0, length(p)
         s[i][j] = historico [i][j]
         */
        
		
        for (i = 0; i < numberOfPairs; i++) { //realiza a perturbação
            
           // printf("path para perturbação \n");
            arraySet(currentPathsPerturba1, i, arrayGet(currentPaths1, i));
            arraySet(currentPathsPerturba2, i, arrayGet(currentPaths2, i));
            
            if(rand() % 2){
                for (j = 0; j < arrayLength(arrayGet(bestPaths1, i)); j++) {
                   // printf("%lu trocou por ", (unsigned long) arrayGet(arrayGet(currentPathsPerturba1, i), j));
                   // printf("%lu ", (unsigned long) arrayGet(arrayGet(bestPaths1, i), j));
                }
                arraySet(currentPathsPerturba1, i, arrayGet(bestPaths1, i));

                //printf("\n");

            }
            else{
                for (j = 0; j < arrayLength(arrayGet(bestPaths2, i)); j++) {
                   // printf("%lu trocou por ", (unsigned long) arrayGet(arrayGet(currentPathsPerturba2, i), j));
                   // printf("%lu ", (unsigned long) arrayGet(arrayGet(bestPaths2, i), j));
                    
                }
                arraySet(currentPathsPerturba2, i, arrayGet(bestPaths2, i));
                //printf("\n");
            }
            
           
        
        }
        
        for (i = 0; i < numberOfPairs; i++) { // Unir os caminhos para simular
            
            arraySet(currentPaths, i, arrayGet(currentPathsPerturba1, i));
            arraySet(currentPaths, i+2, arrayGet(currentPathsPerturba2, i));
        }
        r = simulationSimulate(graph, currentPaths); //função objetivo
		pertCost = r->meanInterval;
       // printf(" pertCost = %.2f\n", pertCost);
        
        
        //BUSCA LOCAL
       
        for (i = 0; i < numberOfPairs; i++) { // BuscaLocal(s0) - para cada Fluxo F
            
            int best =0;
            path = listNext(arrayGet(nodePairs, i)); // newPath(i);
            
            if (path == NULL) {
                
                if (i == numberOfPairs - 1) {
                    run = 0;
                    break ;
                }
                
            }
            
            arraySet(currentPathsAux1, i, prefixTreePath(path));
            
            
            for (f = 0; f < numberOfPairs; f++) { // Unir os caminhos para simular
                
                arraySet(currentPaths, i, arrayGet(currentPathsAux1, i));
                arraySet(currentPaths, i+2, arrayGet(currentPathsPerturba2, i));
            }
            r = simulationSimulate(graph, currentPaths); //função objetivo
			currentCost = r->meanInterval;
           // printf(" Busca Local (s1) Perturbação F%d currentCost = %.2f\n", i, currentCost);
            
            
            if (currentCost < pertCost) {
                
                pertCost = currentCost;
                
                best=1;
             //   printf(" Melhorou busca local  \n");
                
            }
            
            arraySet(currentPathsAux2, i, prefixTreePath(path));
            
            for (f = 0; f < numberOfPairs; f++) { // Unir os caminhos para simular
                
                arraySet(currentPaths, i, arrayGet(currentPathsPerturba1, i));
                arraySet(currentPaths, i+2, arrayGet(currentPathsAux2, i));
            }
            r = simulationSimulate(graph, currentPaths); //função objetivo
            currentCost = r->meanInterval;
            
          //  printf(" Busca Local (s2) Perturbação F%d currentCost = %.2f\n", i, currentCost);
            
            if (currentCost < pertCost) {
                
                pertCost = currentCost;
                best=2;
               // printf(" Melhorou busca local \n");
                
            }
            
            
            
            if(best==1){
                arraySet(currentPaths1, i, arrayGet(currentPathsAux1, i));
                if(pertCost<bestCost){ //criterio de aceitação
                    arraySet(bestPaths1, i, arrayGet(currentPaths1, i));
                    arraySet(bestPaths2, i, arrayGet(currentPaths2, i));
                    bestCost=pertCost;
                    printf(" Melhorou iteração %d  \n",iteracao);
                    printf(" BestCost = %.2f\n", bestCost);
                    bestTime = ((float)clock() - t)/((CLOCKS_PER_SEC/1000));
                    printf("Tempo de execucao: %lf \n", ((double)clock() - t)/((CLOCKS_PER_SEC/1000))); //conversão para double
					rf=r;
     		    fprintf(arq,"%d	%lu	%lu\n",iteracao, (unsigned long)bestCost, ((unsigned long)bestTime));
		    //fprintf(arq,"*");
                  /*  for (i = 0; i < arrayLength(rf->flow); i++) {
						printf("Fluxo   %d: %d  %d  %d  \n", i, (int) arrayGet(rf->flow,i), (int) arrayGet(rf->time,i), (int) arrayGet(rf->delivery,i));

					}
                   */
                    tentativas=0;
                    
                }
                
            }else if(best==2){
                if(pertCost<bestCost){ //criterio de aceitação
                    arraySet(bestPaths1, i, arrayGet(currentPaths1, i));
                    arraySet(bestPaths2, i, arrayGet(currentPaths2, i));
                    bestCost=pertCost;
                    bestTime = ((float)clock() - t)/((CLOCKS_PER_SEC/1000));
                    printf(" Melhorou iteração %d  \n",iteracao);
                    printf(" BestCost = %.2f\n", bestCost);
					printf("Tempo de execucao: %lf \n", ((double)clock() - t)/((CLOCKS_PER_SEC/1000))); //conversão para double
					rf=r;
		    fprintf(arq,"%d	%lu	%lu\n",iteracao, (unsigned long)bestCost, ((unsigned long)bestTime));		
			//fprintf(arq,"*");
                  /*  for (i = 0; i < arrayLength(rf->flow); i++) {
						printf("Fluxo   %d: %d  %d  %d  \n", i, (int) arrayGet(rf->flow,i), (int) arrayGet(rf->time,i), (int) arrayGet(rf->delivery,i));

					}
                   */
                    tentativas=0;

                }

                
            }else{
                arraySet(currentPaths1, i, arrayGet(currentPathsPerturba1, i));
                arraySet(currentPaths2, i, arrayGet(currentPathsPerturba2, i));
               
					
                //printf(" Tentativa %d  \n",tentativas);
            }
            
            
            
        }
//        fprintf(arq,"%d	%lu	%lu\n",iteracao, (unsigned long)bestCost, ((unsigned long)bestTime)); 

        tentativas++;
        iteracao++;

       
    }
    
     
    fprintf(arq,"max	%lu     %lu\n", (unsigned long)bestCost, ((unsigned long)bestTime)); 
   
    
 	//fprintf(arq,"Best path set has cost %.2f and is:\n", bestCost);
    /* Imprimir Custo por Fluxo
    fprintf(arq,"Fluxo	Custo	Vazão\n");
	for (i = 0; i < arrayLength(bestPaths1); i++) {
        
		for (j = 0; j < arrayLength(arrayGet(bestPaths1, i)); j++) {
			
			fprintf(arq,"%lu ", (unsigned long) arrayGet(arrayGet(bestPaths1, i), j));
			
			
            
		}
        fprintf(arq, "	%lu	%lu\n",(unsigned long) arrayGet(rf->flow, i), (unsigned long)(CLOCKS_PER_SEC/(unsigned long) arrayGet(rf->flow, i)));
        
        for (j = 0; j < arrayLength(arrayGet(bestPaths2, i)); j++) {
            
            fprintf(arq,"%lu ",(unsigned long) arrayGet(arrayGet(bestPaths2, i), j));
        }
		fprintf(arq, "	%lu	%lu\n",(unsigned long) arrayGet(rf->flow, i+1), (unsigned long)(CLOCKS_PER_SEC/(unsigned long) arrayGet(rf->flow, i+1)));
		
	}
    */
	arrayFree(bestPaths1);
	free(bestPaths1);
	
    
    arrayFree(bestPaths2);
    free(bestPaths2);
    
    arrayFree(currentPaths1);
    free(currentPaths1);
    
    arrayFree(currentPaths2);
    free(currentPaths2);

    
    arrayFree(currentPathsAux1);
    free(currentPathsAux1);
    
    arrayFree(currentPathsAux2);
    free(currentPathsAux2);

    
    arrayFree(currentPathsPerturba1);
    free(currentPathsPerturba1);
    
    arrayFree(currentPathsPerturba2);
    free(currentPathsPerturba2);
    
    arrayFree(currentPaths);
    free(currentPaths);


	/*
	 * Free everything.
	 */

	listFreeWithData(dst);
	free(dst);
	listFreeWithData(src);
	free(src);
	graphFree(graph);
	free(graph);
    
    

	for (i = 0; i < numberOfPairs; i++) {

		pathList = arrayGet(nodePairs, i);
		for (path = listBegin(pathList); path; path = listNext(pathList)) prefixTreePrune(path);
		listFree(pathList);
		free(pathList);
	}

	arrayFree(nodePairs);
	free(nodePairs);
	fclose(arq);
	

	return(0);
}

