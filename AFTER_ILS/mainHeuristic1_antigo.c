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

#include "heuristics.h"
#include "dijkstra.h"

int main(int argc, char ** argv) {

	int * currentSrc, * currentDst;
	int i, j, numberOfPairs, run, dif;
	t_graph * graph;
	t_list * pathList;
	t_list * src, * dst;
	t_prefixTreeNode * path;
	t_array * nodePairs;
	t_array * currentPaths1,* currentPaths2, * bestPaths1, * bestPaths2 ;
	float currentCost, bestCost, currentCost2;
	int numberOfPathsPerFlow = 100l; //Quantidade de melhores caminhos gerados para cada fluxos

    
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
	nodePairs = arrayNew(listLength(src));

	i = 0;
	listBegin(src);
	listBegin(dst);
	while(1) {

		currentSrc = listCurrent(src);
		currentDst = listCurrent(dst);
		pathList = yen(graph, * currentSrc, * currentDst, numberOfPathsPerFlow); // gera a lista dos melhores caminhos para cada fluxos
		arraySet(nodePairs, i, pathList);

       // printf("%d paths were generated between nodes %d and %d:\n\n", listLength(pathList), * currentSrc, * currentDst);
       // for (path = listBegin(pathList); path; path = listNext(pathList)) prefixTreePrint(path); //imprime os caminhos gerados para cada fluxos

		i++;
		if (listNext(src) == NULL) break ;
		listNext(dst);
	}

	numberOfPairs = i;
    //printf("number of pair: %d\n", i);
    
	/*
	 * Now comes the expensive part: we generate all combinations 
	 * of paths and simulate them, storing the best combination as
	 * we go.
	 */
	bestCost = INFINITY;
	bestPaths1 = arrayNew(numberOfPairs);
    bestPaths2 = arrayNew(numberOfPairs);
	currentPaths1 = arrayNew(numberOfPairs);
    currentPaths2 = arrayNew(numberOfPairs);

	for (i = 0; i < numberOfPairs; i++) {

		path = listBegin(arrayGet(nodePairs, i));
		arraySet(currentPaths1, i, prefixTreePath(path));
        arraySet(currentPaths2, i, prefixTreePath(path));
        //prefixTreePrint(path);
	}

	run = 1;
    int tentativas=0;
	while(run) {
        tentativas++;
        printf("Tentativa: %d\n",tentativas);
/*printf("Try = %d. List of paths:\n", run++);
for (i = 0; i < arrayLength(currentPaths); i++) {

	for (j = 0; j < arrayLength(arrayGet(currentPaths, i)); j++) {
		
		printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths, i), j));
	}
	printf("\n");
}*/
//printf("Lower Bound = %.2f\n", heuristicMultiplePathInterFlowLowerBound(graph, currentPaths));
//printf("Lower Upper Bound = %.2f\n", heuristicMultiplePathInterFlowLowerUpperBound(graph, currentPaths));
//printf("Upper Upper Bound = %.2f\n", heuristicMultiplePathInterFlowUpperUpperBound(graph, currentPaths));
//printf("Estimate = %.2f\n", heuristicEstimateCost(graph, currentPaths));
	currentCost = simulationSimulate(graph, currentPaths1); //função objetivo
printf("currentCost = %.2f vs bestCost = %.2f\n", currentCost, bestCost);
		if (currentCost < bestCost) {
            
			for (i = 0; i < numberOfPairs; i++) {
                arraySet(bestPaths2, i, arrayGet(bestPaths1, i));
				arraySet(bestPaths1, i, arrayGet(currentPaths1, i));
               
			}
            
            currentCost2 = bestCost;
            
			bestCost = currentCost;
        }else if(currentCost2==INFINITY||currentCost<currentCost2){
            for (i = 0; i < numberOfPairs; i++) {
                arraySet(bestPaths2, i, arrayGet(currentPaths1, i));
            }
            currentCost2=currentCost;
 
        }
        
        
        for (i = 0; i < numberOfPairs; i++) {
         printf("i:%d\n",i);
            dif=0;

            while (!dif) {
                
             path = listNext(arrayGet(nodePairs, i));
            
              
			if (path == NULL) {

				if (i == numberOfPairs - 1) {
					run = 0;
					break ;
				}

				path = listBegin(arrayGet(nodePairs, i));
                arraySet(currentPaths1, i, prefixTreePath(path));
				continue ;
			}
                arraySet(currentPaths2, i, prefixTreePath(path));
                
                for (j = 0; j < arrayLength(arrayGet(currentPaths1, i)); j++) {
                    
                    if(arrayGet(arrayGet(currentPaths2, i), j)!=arrayGet(arrayGet(currentPaths1, i), j)){
                        dif=1;
                        break;
                    }
                }
                
                printf("\n");
                
                
                for (j = 0; j < arrayLength(arrayGet(currentPaths2, i)); j++) {
                    
                    printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths2, i), j));
                }
                printf("\n");
                
                for (j = 0; j < arrayLength(arrayGet(currentPaths1, i)); j++) {
                    
                    printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths1, i), j));
                }
                printf("\n");

            
            arraySet(currentPaths1, i, prefixTreePath(path));
           // prefixTreePrint(path);
            
          //  break ;
            }
		}
        
	}

    printf("Numero de tentativas: %d\n",tentativas);
	printf("Best path 1 set has cost %.2f and is:\n", bestCost/GRAPH_MULTIPLIER);
	for (i = 0; i < arrayLength(bestPaths1); i++) {

		for (j = 0; j < arrayLength(arrayGet(bestPaths1, i)); j++) {
			
			printf("%lu ", (unsigned long) arrayGet(arrayGet(bestPaths1, i), j));
		}
		printf("\n");
	}
    printf("Best path 2 set has cost %.2f and is:\n", currentCost2/GRAPH_MULTIPLIER);
    for (i = 0; i < arrayLength(bestPaths2); i++) {
        
        for (j = 0; j < arrayLength(arrayGet(bestPaths2, i)); j++) {
            
            printf("%lu ", (unsigned long) arrayGet(arrayGet(bestPaths2, i), j));
        }
        printf("\n");
    }

	arrayFree(bestPaths1);
	free(bestPaths1);
	
    
    arrayFree(bestPaths2);
    free(bestPaths2);
    
    arrayFree(currentPaths1);
    free(currentPaths1);
    
    arrayFree(currentPaths2);
    free(currentPaths2);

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

	return(0);
}

