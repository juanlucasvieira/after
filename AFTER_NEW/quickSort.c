#include "quickSort.h"

int partitionf(float * values, int * indexes, int begin_index, int end_index, int descending) { // indexes is the array of AP IDs
	float v, temp;
	int v2, temp2;
	int i,pivot;
	v=values[begin_index];
	v2=indexes[begin_index];
	i=begin_index;
	pivot=end_index+1;
	do {
        if (descending) {
            do
                i++;
            while(i<=end_index && values[i] > v); //Descending order
            do
                pivot--;
            while(v > values[pivot]);
        } else {
            do
                i++;
            while(i<=end_index && values[i] < v); //Ascending order
            do
                pivot--;
            while(v < values[pivot]);
        }
		if(i < pivot) {
			temp=values[i];
			values[i]=values[pivot];
			values[pivot]=temp;
			temp2=indexes[i];
			indexes[i]=indexes[pivot];
			indexes[pivot]=temp2;
		}
	} while(i < pivot);
	values[begin_index]=values[pivot];
	values[pivot]=v;
	indexes[begin_index]=indexes[pivot];
	indexes[pivot]=v2;
	return(pivot);
}

void quickSort(float * values, int * indexes, int begin_index, int end_index, int descending) {
	int p;
	if(begin_index < end_index) {
		p = partitionf(values, indexes, begin_index, end_index, descending);
		quickSort(values, indexes, begin_index, p - 1, descending);
		quickSort(values, indexes, p + 1, end_index, descending);
	}
}