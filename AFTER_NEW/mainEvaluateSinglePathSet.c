#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <time.h>
#include <sys/resource.h>

#define _ISOC99_SOURCE
#include <math.h>

#include "graph.h"
#include "parserOnlyPaths.h"
#include "prefixTree.h"
#include "list.h"
#include "array.h"
#include "simulationh2.h"
#include "memory.h"
#include "float.h"

#include "heuristics.h"
#include "dijkstra.h"

//#include "evaluateSimulationAux.h"
//#include "evaluateSimulationAuxB.h"

t_list * buildCombinations(t_array * staArray, int sta_index, t_array * apArray, t_array * linksArray){
	t_list * combinations = listNew();
	for (int i = 0; i < arrayLength(apArray); i++) {
		t_array * link = arrayNew(2);
		arraySet(link, 0, arrayGet(staArray, sta_index));
		arraySet(link, 1, arrayGet(apArray, i));
		//printf("Link combination: %d -> %d\n", (int) arrayGet(staArray, sta_index), (int) arrayGet(apArray, i));
		arraySet(linksArray, sta_index, link);
		if(sta_index + 1 < arrayLength(staArray)){
			t_list * comb_aux = buildCombinations(staArray, sta_index + 1, apArray, linksArray);
			t_array * comb;
			for (comb = listBegin(comb_aux); comb; comb = listNext(comb_aux)) { // TRANSFER from comb_aux to combinations;
				/*
				printf("********\nTransfer:\n");
				for (int j = 0; j < arrayLength(comb); j++) {
					printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(comb, j), 0), (int) arrayGet(arrayGet(comb, j), 1));
				}
				*/
				listAdd(combinations, comb);
			}
			listFree(comb_aux);
		} else {
			/*
			printf("********\nAssociations:\n");
			for (int j = 0; j < arrayLength(linksArray); j++) {
				printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(linksArray, j), 0), (int) arrayGet(arrayGet(linksArray, j), 1));
			}
			printf("********\n");
			*/
			t_array * combination = arrayNew(arrayLength(linksArray));
			arrayCopy(combination, linksArray);
			listAdd(combinations, combination);
		}
	}
	return combinations;
}

void printAllCombinations(t_list * combinations){
	t_array * combination;
	for (combination = listBegin(combinations); combination; combination = listNext(combinations)) { 
		printCombination(combination);
	}
}

void printCombination(t_array * combination){
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(combination, j), 0), (int) arrayGet(arrayGet(combination, j), 1));
	}
	printf("********\n");
}

int main(int argc, char ** argv) {

	int * currentNode;
	int i, j;
	t_graph * graph;
	t_list * parsedPathList;
	t_array * currentPaths;
	t_return * r;
	t_list * parsedPath;
	t_array * newPath;
	struct rusage usage;
	t_list * flt;
	t_array * flowTimes;
	int * currentFlt;

	t_list * ftx;
	t_array * txDurations;
	int * currentTxTime;

	t_list * stas, * aps;
	int * currentSta, * currentAp;
	t_array * apArray;
	t_array * staArray;
	t_array * linksArray;
	t_list * allCombinations;

	if (argc != 2) {

		fprintf(stderr, "Use: %s <input>\n", argv[0]);
		exit(1);
	}

	MALLOC(r, sizeof(t_return));

	graph = parserParse(argv[1], & stas, & aps, & parsedPathList, & flt, & ftx);

	staArray = arrayNew(listLength(stas));
	apArray = arrayNew(listLength(aps));
	linksArray = arrayNew(listLength(stas));

	int index = 0;
	for (currentSta = listBegin(stas); currentSta; currentSta = listNext(stas)) {
		//printf(">>>> %d", (void *) ((unsigned long) (* currentAp)));
		arraySet(staArray, index, (void *) ((unsigned long) (* currentSta)));
		index++;
	}
	index = 0;
	for (currentAp = listBegin(aps); currentAp; currentAp = listNext(aps)) {
		//printf(">>>> %d", (void *) ((unsigned long) (* currentAp)));
		arraySet(apArray, index, (void *) ((unsigned long) (* currentAp)));
		index++;
	}

	listFreeWithData(stas);
	listFreeWithData(aps);

	allCombinations = buildCombinations(staArray, 0, apArray, linksArray);

	printAllCombinations(allCombinations);
	
	printf("%d combinations were generated for %d stations and %d APs.\n", listLength(allCombinations), arrayLength(staArray), arrayLength(apArray));
	


	//exit(0);

	currentPaths = arrayNew(listLength(parsedPathList));

	flowTimes = arrayNew(listLength(flt));
	listBegin(flt);

	txDurations = arrayNew(listLength(ftx));
	listBegin(ftx);

	i = 0;

	for (parsedPath = listBegin(parsedPathList); parsedPath; parsedPath = listNext(parsedPathList)) {

		currentFlt = listCurrent(flt);
		arraySet(flowTimes, i, (void *) ((unsigned long) (* currentFlt))); // atribui o intevalo do fluxo

		currentTxTime = listCurrent(ftx);
		arraySet(txDurations, i, (void *) ((unsigned long) (* currentTxTime))); // atribui o tempo de transmissao de um frame

		j = 0;
		newPath = arrayNew(listLength(parsedPath));
		for (currentNode = listBegin(parsedPath); currentNode; currentNode = listNext(parsedPath)) {
			arraySet(newPath, j++, (void *) ((unsigned long) (* currentNode)));
		}

		listFreeWithData(parsedPath);
		arraySet(currentPaths, i++, newPath);
		listNext(flt);
		listNext(ftx);
	}
	listFreeWithData(flt);
	free(flt);
	listFreeWithData(ftx);
	free(ftx);
	listFreeWithData(parsedPathList);
	free(parsedPathList);
		
#ifdef OLD

	printf("Trying path set:\n");
	for (i = 0; i < arrayLength(currentPaths); i++) {

		for (j = 0; j < arrayLength(arrayGet(currentPaths, i)); j++) {
			
			printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths, i), j));
		}
		printf("\n");
	}
fflush(stdout);
#endif

	t_array * bestCombination;
	float bestInterval = FLT_MAX;
	t_array * combination;
	for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) { 
		printf("Trying combination...\n");
		printCombination(combination);
		r = simulationSimulate(graph, combination, flowTimes, txDurations);
		float aggregatedInterval = 0;
		for (j = 0; j < i; j++) {
			printf("Flow %d cost: %.2f\n", j, r->meanIntervalPerFlow[j]);
			aggregatedInterval += r->meanIntervalPerFlow[j];
		}
		if(aggregatedInterval < bestInterval){
			bestInterval = aggregatedInterval;
			bestCombination = combination;
		}
		free(r);
	}

	printf("Best combination:");
	printCombination(bestCombination);
	
	/*
	r = simulationSimulate(graph, currentPaths, flowTimes, txDurations);

	getrusage(RUSAGE_SELF, & usage);
	printf("Done in %.6f\n", usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1.0e6);
	for (j = 0; j < i; j++) {
		printf("Flow %d cost: %.2f\n", j, r->meanIntervalPerFlow[j]);
	}
	//printf("%.2f\n", currentCost / GRAPH_MULTIPLIER);
	return(0);
	*/
}

