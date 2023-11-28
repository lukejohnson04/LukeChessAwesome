#include "c_array.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <malloc.h>


static void grow_if_full(CArray* arr);


void CArray_reserve(CArray* arr, size_t n_capacity);

void CArray_init(CArray* arr, const size_t elemSize) {
	arr->data = NULL;
	arr->elemSize = elemSize;
	arr->size = 0;
	arr->capacity = 0;
	CArray_reserve(arr, 16);
}

void CArray_terminate(CArray* arr) {
	if (!arr) {
		return;
	}
	memset(arr->data, 0, sizeof(arr->elemSize * arr->capacity));
	free(arr->data);
	free(arr);
}


static void CArray_reserve(CArray* arr, size_t n_capacity) {
	if (arr->capacity >= n_capacity) {
		return;
	}
	arr->capacity = n_capacity;
	if (arr == NULL) {
		printf("ERROR: trying to reserve when array is null!\n");
		return;
	}
	const size_t size = arr->capacity * arr->elemSize;
	if (size) {
		void *temp = realloc(arr->data, size);
		if (temp == NULL) {
			printf("ERROR!!!!\n");
			return;
		}
		arr->data = temp;
		
	}
}

static void grow_if_full(CArray* arr) {
	if (arr->size == arr->capacity) {
		const size_t n_capacity = arr->capacity == 0 ? 1 : arr->capacity * 2;
		CArray_reserve(arr, n_capacity);
	}
}

void* CArray_get(CArray* arr, const size_t index) {
	return &((char*)arr->data)[index * arr->elemSize];
}


void CArray_swap(CArray* arr, const size_t index1, const size_t index2) {
	void* temp = malloc(arr->elemSize);
	if (temp == NULL) {
		printf("Malloc returned null!!! UH OH!!!!\n");
		return;
	}
	memcpy(temp, CArray_get(arr, index1), arr->elemSize);
	memcpy(CArray_get(arr, index1), CArray_get(arr, index2), arr->elemSize);
	memcpy(CArray_get(arr,index2), temp, arr->elemSize);
	free(temp);
}


void* CArray_back(CArray* arr) {
	return CArray_get(arr, arr->size - 1);
}

void CArray_pop_back(CArray* arr) {
	if (arr->size == 0) {
		printf("Can't pop back when size is 0!\n");
		return;
	} if (arr == NULL) {
		printf("ERROR: array hasn't been initialized!\n");
		return;

	}
	arr->size--;
}


void CArray_push_back(CArray* arr, const void* elem) {
	grow_if_full(arr);
	arr->size++;
	memcpy(CArray_back(arr), elem, arr->elemSize);
}

void CArray_remove(CArray* arr, const size_t index) {
	if (index != arr->size - 1) {
		memcpy(CArray_get(arr, index), CArray_back(arr), arr->elemSize);
	}
	arr->size--;
}


void CArray_clear(CArray *arr) {
	arr->size = 0;
}