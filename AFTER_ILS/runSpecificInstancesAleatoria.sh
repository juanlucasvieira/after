#!/bin/bash

if [ $# -ne 1 ]
then
	echo "Use: $0 <topology> <inst_dir>"
	exit 1
fi

TOPOFILE=$1
#INSTDIR=$2

INPUTFILE=$(mktemp /tmp/SPF3_XXX)

# Generate sets of flows and run programs
for i in $TOPOFILE/*.inst
do
	for j in $(seq 1 3);
	do
		
		cat $TOPOFILE $i > $INPUTFILE
		./heuristicILS $INPUTFILE $j
		#echo $TOPOFILE $i $j
	done	

done

rm -f $INPUTFILE

