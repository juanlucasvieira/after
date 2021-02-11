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

int genRadomScenarios(int numberOfNodes, int numberOfFlows, char *fileName){

 //RANDOM
	int numberOfPairs=(numberOfNodes-1)*(numberOfNodes-2);
	
	t_array * sourceNode, * destNode, *flowTime;
	
	sourceNode = arrayNew(numberOfPairs);
	destNode = arrayNew(numberOfPairs);
	
	flowTime = arrayNew(3);	
	arraySet(flowTime, 0, 7031); 
	arraySet(flowTime, 1, 3515); 
	arraySet(flowTime, 2, 1757); 
	
	int p=0;
	for(int s=0; s<numberOfNodes-1;s++){
		for(int d=0; d<numberOfNodes-1;d++){
			if(s!=d){
				//printf("path%d: %d %d\n",p, s, d);
				arraySet(sourceNode, p, s); 
				arraySet(destNode, p, d); 
				p++;
			}
		}
	}
	

    
	FILE *arq_top;
    char arq_name[25];
	sprintf(arq_name,fileName);
  
    arq_top = fopen(arq_name, "w");
    
	
	srand (time(NULL));
	
	
	for(int scenario=0; scenario<500;scenario++){
	  
		
		    printf("scenario:%d\n",scenario);
			
			int p = rand() % numberOfPairs;
			
			
			if(numberOfFlows==3){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			}
			if(numberOfFlows==6){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
		   
		}
		if(numberOfFlows==9){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
		   
		}
		if(numberOfFlows==12){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
		  }
		  if(numberOfFlows==15){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
		  } 
		  if(numberOfFlows==18){
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
			
			
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,0));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				fprintf(arq_top,"%d	%d	%d,", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,1));
				
				p = rand() % numberOfPairs;
				printf("path: %d -> %d	flow:%d\n\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
				
				fprintf(arq_top,"%d	%d	%d\n", arrayGet(sourceNode, p), arrayGet(destNode,p), arrayGet(flowTime,2));
		  } 
		}
	  
	  fclose(arq_top);
	  return 0;
	

}


int readScenarios(char *fileName,int numberOfFlows){

    t_list * src, * dst, ** flt;
	int * l_sourceNode[3000][numberOfFlows], * l_destNode[3000][numberOfFlows], *l_flowTime[3000][numberOfFlows];
	 
	FILE *arq_top;
    char arq_name[25];
	sprintf(arq_name, fileName);
  
    arq_top = fopen(arq_name, "r");
   
      char line[200]; 
	  char  *l_flow, *l_flows[3];
	  int sc=0;
      
      
      char p[numberOfFlows][100];
     
      
      while (fgets(line, sizeof(line), arq_top)) {
		
	
        printf("The line is: %s\n", line); 
        
        if(numberOfFlows==3)
			sscanf(line, "%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2]);
		if(numberOfFlows==6)
			sscanf(line, "%[^,],%[^,],%[^,],%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2],&p[3],&p[4],&p[5]);
		if(numberOfFlows==9)
			sscanf(line, "%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2],&p[3],&p[4],&p[5],&p[6],&p[7],&p[8]);
		if(numberOfFlows==12)
			sscanf(line, "%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2],&p[3],&p[4],&p[5],&p[6],&p[7],&p[8],&p[9],&p[10],&p[11]);
		if(numberOfFlows==15)
			sscanf(line, "%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2],&p[3],&p[4],&p[5],&p[6],&p[7],&p[8],&p[9],&p[10],&p[11],&p[12],&p[13],&p[14]);
		if(numberOfFlows==18)
			sscanf(line, "%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,],%[^,]", &p[0], &p[1], &p[2],&p[3],&p[4],&p[5],&p[6],&p[7],&p[8],&p[9],&p[10],&p[11],&p[12],&p[13],&p[14],&p[15],&p[16],&p[17]);
		
	
			
		for(int flows=0;flows<numberOfFlows;flows++){
		    
		    int p_flow[numberOfFlows];
		    
		    sscanf(p[flows], "%d	%d	%d", &p_flow[0], &p_flow[1], &p_flow[2]);
		    			
			l_sourceNode[sc][flows]=p_flow[0];
			l_destNode[sc][flows]=p_flow[1];			 
			l_flowTime[sc][flows]=p_flow[2];
		}
		
		sc++;
		
	}
	fclose(arq_top);
	
	
	FILE *arq_src;
   // char arq_name[25];
	sprintf(arq_name,"ns3/source");
  
    arq_src = fopen(arq_name, "w");
	fprintf(arq_src,"{");
	for(int scenario=0; scenario<500;scenario++){
		
		
		
		fprintf(arq_src,"{");
		printf("scenario: %d\n", scenario);
		for(int flows=0;flows<numberOfFlows;flows++){
			
			printf( "source: %d\n", l_sourceNode[scenario][flows] ); 
			//listAdd(src, l_sourceNode[scenario][flows]);
			printf( "destination: %d\n", l_destNode[scenario][flows] ); 
			//listAdd(dst,  l_destNode[scenario][flows]); 
			printf( "FlowTime: %d\n", l_flowTime[scenario][flows] ); 
			//arraySet(flowTimes, flows,l_flowTime[scenario][flows]); 
			
			fprintf(arq_src,"%d,",l_sourceNode[scenario][flows]);
      	
			
		
		
		}
		fprintf(arq_src,"},");
		
	}	
		fprintf(arq_src,"};");
		fclose(arq_src);
		
	FILE *arq_dst;
   // char arq_name[25];
	sprintf(arq_name,"ns3/sink");
  
    arq_dst = fopen(arq_name, "w");
	fprintf(arq_dst,"{");
	for(int scenario=0; scenario<500;scenario++){
		
		
		fprintf(arq_dst,"{");
		printf("scenario: %d\n", scenario);
		for(int flows=0;flows<numberOfFlows;flows++){
			
			printf( "source: %d\n", l_sourceNode[scenario][flows] ); 
			//listAdd(src, l_sourceNode[scenario][flows]);
			printf( "destination: %d\n", l_destNode[scenario][flows] ); 
			//listAdd(dst,  l_destNode[scenario][flows]); 
			printf( "FlowTime: %d\n", l_flowTime[scenario][flows] ); 
			//arraySet(flowTimes, flows,l_flowTime[scenario][flows]); 
			
			fprintf(arq_dst,"%d,",l_destNode[scenario][flows]);
      	
			
		
		}
		fprintf(arq_dst,"},");
		
	}	
		fprintf(arq_dst,"};");
		fclose(arq_dst);	
	
	
		
		return(0);
}


int genRandomTopology(int numberOfNodes, int areaX, int areaY, char * fileName){

	int posX, posY;

	srand (time(NULL));
	
	FILE *arq_top;
    char arq_name[25];
	sprintf(arq_name,fileName);
  
    arq_top = fopen(arq_name, "w");
    
    
	for(int node=0; node<numberOfNodes;node++){
	  
		
		    //printf("node:%d\n",node);
			
			posX = rand() % areaX;
			posY = rand() % areaY;
			
			
			fprintf(arq_top,"initialAlloc->Add (Vector (%d , %d, 0));\n", posX ,posY);
			
			printf("%d	%d\n", posX ,posY);
			
	}	
	fclose(arq_top);	

return 0;
}

int genGridTopology(int numberOfNodesX, int numberOfNodesY, int distX, int distY, char * fileName){

	int posX=0;
	int posY=0;

	FILE *arq_top;
    char arq_name[25];
	sprintf(arq_name,fileName);
  
    arq_top = fopen(arq_name, "w");
    
    
	for(int i=0; i<numberOfNodesY;i++){
		for(int j=0; j<numberOfNodesX;j++){
	  
			
			fprintf(arq_top,"initialAlloc->Add (Vector (%d , %d, 0));\n", posX ,posY);
			
			printf("%d	%d\n", posX ,posY);
		    
			posY += distY;
			
			
		}
		posX += distX;
		posY=0;	
	}	
	fclose(arq_top);	

return 0;
}

int main(int argc, char ** argv) {

   
    int numberOfNodes=30;
    int numberOfFlows=18; 
    
    //Random
    int areaX = 100;
    int areaY = 100;
    
    //Grid
    int numberOfnodesX = 8;
    int numberOfnodesY = 7;
    int distX = 15;
    int distY = 15;
    
    
    //Generates Random Topology
	//genRandomTopology(numberOfNodes, areaX, areaY, "ns3/posRandomTop30");
	
	//Generates Grid Topology 
	genGridTopology(numberOfnodesX, numberOfnodesY, distX, distY, "ns3/ScenarioRand2Top30");
	
    //Generates 3000 random scenarios for n-flow combining pairs of nodes (source->sink)
	//genRadomScenarios(numberOfNodes,numberOfFlows,"ns3/ScenarioRandom18");
	
	//Reads generated scenarios and make files ns3/source e ns3/sink for NS3 input
	//readScenarios("ns3/ScenarioRandom18",numberOfFlows);
	
	
		
  
	
	return(0);
}

