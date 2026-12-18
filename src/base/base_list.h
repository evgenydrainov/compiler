#pragma once

#include "base_types.h"

template <typename T>
struct List
{
	struct iterator
	{
		T *node;

		iterator &operator++()
		{
			node = static_cast<T *>(node->next);
			return *this;
		}

		T * operator*()
		{
			return node;
		}

		bool operator!=(iterator other) const
		{
			return node != other.node;
		}
	};

	T *head;
	T *tail;
	usize count;

	iterator begin() { return {head};    }
	iterator end()   { return {nullptr}; }
};

template <typename T>
inline void
Append(List<T> *list, IDENTITY(T) *node)
{
	Assert(!node->next);

	if (list->head)
	{
		list->tail->next = node;
		list->tail = node;
	}
	else
	{
		list->head = node;
		list->tail = node;
	}

	list->count++;
}
