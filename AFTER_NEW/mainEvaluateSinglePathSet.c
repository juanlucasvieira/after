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
#include "simulation.h"

#include "heuristics.h"
#include "dijkstra.h"

#include "evaluateSimulationAux.h"
#include "evaluateSimulationAuxB.h"

int main(int argc, char ** argv) {

	int * currentNode;
	int i, j;
	t_graph * graph;
	t_list * parsedPathList;
	t_array * currentPaths;
	float currentCost;
	t_list * parsedPath;
	t_array * newPath;
	struct rusage usage;

	if (argc != 2) {

		fprintf(stderr, "Use: %s <input>\n", argv[0]);
		exit(1);
	}

	graph = parserParse(argv[1], & parsedPathList);
	currentPaths = arrayNew(listLength(parsedPathList));

	i = 0;
	for (parsedPath = listBegin(parsedPathList); parsedPath; parsedPath = listNext(parsedPathList)) {

		j = 0;
		newPath = arrayNew(listLength(parsedPath));
		for (currentNode = listBegin(parsedPath); currentNode; currentNode = listNext(parsedPath)) {

			arraySet(newPath, j++, (void *) ((unsigned long) (* currentNode)));
		}

		listFreeWithData(parsedPath);
		arraySet(currentPaths, i++, newPath);
	}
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

	currentCost = simulationSimulate(graph, currentPaths);

	getrusage(RUSAGE_SELF, & usage);
	printf("Done in %.6f\n", usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1.0e6);
	printf("%.2f\n", currentCost / GRAPH_MULTIPLIER);
	return(0);
}

