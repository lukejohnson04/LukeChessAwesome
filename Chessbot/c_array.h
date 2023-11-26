#pragma once
#include <stddef.h>

typedef struct {
	void* data;
	size_t elemSize;
	size_t size;
	size_t capacity;
} CArray;

void CArray_init(CArray* arr, const size_t elemSize);
void CArray_terminate(CArray* arr);
void CArray_remove(CArray* arr, const size_t index);
void* CArray_get(CArray* arr, const size_t index);
void* CArray_back(CArray* arr);
void CArray_push_back(CArray* arr, const void* elem);
void CArray_pop_back(CArray* arr);
void CArray_clear(CArray* arr);
void CArray_swap(CArray* arr, const size_t index1, const size_t index2);
