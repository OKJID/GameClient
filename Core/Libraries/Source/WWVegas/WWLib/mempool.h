/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : WWLib                                                        *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/wwlib/mempool.h                              $*
 *                                                                                             *
 *                       Author:: Greg Hjelstrom                                               *
 *                                                                                             *
 *                     $Modtime:: 9/26/01 3:11p                                               $*
 *                                                                                             *
 *                    $Revision:: 9                                                           $*
 *                                                                                             *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#pragma once

#include "bittype.h"
#include "WWDebug/wwdebug.h"
#include "mutex.h"
#include "GgcRuntimeFlags.h"
#include <new>
#include <stdlib.h>
#include <stddef.h>



/**********************************************************************************************
** ObjectPoolClass
**
** This class is designed to allocate blocks of objects of type T and then dole them out
** to you individually.  The motivation for it is the situation where you are allocating
** and freeing lots of little objects directly off the heap.  Through the use of this
** class, far fewer allocations will be actually made.
**
** Example Usage:
**
** ObjectPoolClass<ListNodeClass,256>  NodePool;
** ListNodeClass * node = NodePool.Allocate_Object();
** NodePool.Free_Object(node);
**
**********************************************************************************************/
template<class T,int BLOCK_SIZE = 64>
class ObjectPoolClass
{
public:

	ObjectPoolClass();
	~ObjectPoolClass();

	T *		Allocate_Object();
	void		Free_Object(T * obj);

	T *		Allocate_Object_Memory();
	void		Free_Object_Memory(T * obj);

protected:

	T	*		FreeListHead;
#ifdef __APPLE__
	void **	BlockListHead;
#else
	uint32 *	BlockListHead;
#endif
	int		FreeObjectCount;
	int		TotalObjectCount;
	FastCriticalSectionClass ObjectPoolCS;

};



/**********************************************************************************************
** AutoPoolClass
**
** This class is designed to be derived from in order to give your class built-in
** object pool behavior.  The new and delete operators for your class will call
** to the internal ObjectPoolClass for fast allocation and de-allocation.  This
** is very well suited to being the base class for a list node class for example.
**
** Notes:
** - The array forms of new and delete are not supported
** - You must define the instance of the static object pool (Allocator)
** - You can't derive a class from a class that is derived from AutoPoolClass
**   because its size won't match but it will try to use the same pool...
**
** Example Usage:
** --------------
**
** ListNode.h:
** class ListNodeClass : public AutoPoolClass<ListNodeClass,256>
** {
**		ListNodeClass *	Next;
**		void *				Data;
** };
**
** ListNode.cpp:
** DEFINE_AUTO_POOL(ListNodeClass);
**
** function do_stuff() {
**		ListNodeClass * node = new ListNodeClass;
**		delete node;
** }
**
**********************************************************************************************/
template<class T, int BLOCK_SIZE = 64>
class AutoPoolClass
{
public:

	static void *	operator new(size_t size);
	static void		operator delete(void * memory);

private:

	// not implemented
	static void *	operator new [] (size_t size);
	static void		operator delete[] (void * memory);

	// This must be staticly declared by user
	static ObjectPoolClass<T,BLOCK_SIZE>	Allocator;

};

/*
** DEFINE_AUTO_POOL(T,BLOCKSIZE)
** Macro to declare the allocator for your class.  Put this in the cpp file for
** the class.
*/
#if defined(_MSC_VER) && _MSC_VER < 1300
#define DEFINE_AUTO_POOL(T,BLOCKSIZE) \
ObjectPoolClass<T,BLOCKSIZE> AutoPoolClass<T,BLOCKSIZE>::Allocator;
#else
#define DEFINE_AUTO_POOL(T,BLOCKSIZE) \
template<>\
ObjectPoolClass<T,BLOCKSIZE> AutoPoolClass<T,BLOCKSIZE>::Allocator = {}
#endif


template<class T,int BLOCK_SIZE>
ObjectPoolClass<T,BLOCK_SIZE>::ObjectPoolClass() :
	FreeListHead(nullptr),
	BlockListHead(nullptr),
	FreeObjectCount(0),
	TotalObjectCount(0)
{
}

template<class T,int BLOCK_SIZE>
ObjectPoolClass<T,BLOCK_SIZE>::~ObjectPoolClass()
{
#if defined(GGC_RENDER_BACKEND_BGFX)
	// GenOnline @bugfix bobtista 04/05/2026 The legacy engine leaves
	// some global multi-list users alive until process teardown. The static
	// AutoPoolClass allocators can then destruct after their list owners,
	// walking stale pool metadata and producing misleading crash reports during
	// exit. Let the OS reclaim these small pools on process termination; set
	// GGC_STRICT_POOL_SHUTDOWN=1 when specifically auditing shutdown leaks.
	// GenOnline @bugfix bobtista 11/07/2026 Was Apple-only; the win64
	// SDL3 build crashed 0xC0000005 in this destructor on every process exit
	// (WER dump: main thread inside _execute_onexit_table reading the poisoned
	// block chain after the mempool.h:216 assert), so the guard now covers all
	// bgfx builds. The dx8/retail lane keeps the legacy strict teardown.
	if (!GgcFlags::Enabled(GgcFlag_StrictPoolShutdown))
	{
		return;
	}
#endif
	// assert that the user gave back all of the memory he was using
	WWASSERT(FreeObjectCount == TotalObjectCount);

	// delete all of the blocks we allocated
	int block_count = 0;
	while (BlockListHead != nullptr) {
#ifdef __APPLE__
		void ** next_block = (void **)*BlockListHead;
#else
		uint32 * next_block = *(uint32 **)BlockListHead;
#endif
		::operator delete(BlockListHead);
		BlockListHead = next_block;
		block_count++;
	}
	WWASSERT(block_count == TotalObjectCount / BLOCK_SIZE);
}



// If there are no free objects, another block of objects will be allocated.
template<class T,int BLOCK_SIZE>
T * ObjectPoolClass<T,BLOCK_SIZE>::Allocate_Object()
{
	// allocate memory for the object
	T * obj = Allocate_Object_Memory();

	// construct the object in-place
	return new (obj) T;
}

template<class T,int BLOCK_SIZE>
void ObjectPoolClass<T,BLOCK_SIZE>::Free_Object(T * obj)
{
	// destruct the object
	obj->T::~T();

	// release the memory
	Free_Object_Memory(obj);
}

template<class T,int BLOCK_SIZE>
T * ObjectPoolClass<T,BLOCK_SIZE>::Allocate_Object_Memory()
{
	FastCriticalSectionClass::LockClass lock(ObjectPoolCS);

	if ( FreeListHead == nullptr ) {

		// No free objects, allocate another block
#ifdef __APPLE__
		void ** tmp_block_head = BlockListHead;
		BlockListHead = (void**)::operator new( sizeof(T) * BLOCK_SIZE + sizeof(void **));
		// Link this block into the block list
		*BlockListHead = tmp_block_head;
#else
		uint32 * tmp_block_head = BlockListHead;
		BlockListHead = (uint32*)::operator new( sizeof(T) * BLOCK_SIZE + sizeof(uint32 *));
		// Link this block into the block list
		*(void **)BlockListHead = tmp_block_head;
#endif

		// Link the objects in the block into the free object list
		FreeListHead = (T*)(BlockListHead + 1);
		for ( int i = 0; i < BLOCK_SIZE; i++ ) {
			*(T**)(&(FreeListHead[i])) = &(FreeListHead[i+1]);	// link up the elements
		}
		*(T**)(&(FreeListHead[BLOCK_SIZE-1])) = nullptr;				// Mark the end

		FreeObjectCount += BLOCK_SIZE;
		TotalObjectCount += BLOCK_SIZE;
	}

	T * obj = FreeListHead;						// Get the next free object
	FreeListHead = *(T**)(FreeListHead);	// Bump the Head
	FreeObjectCount--;

	return obj;
}


template<class T,int BLOCK_SIZE>
void ObjectPoolClass<T,BLOCK_SIZE>::Free_Object_Memory(T * obj)
{
	FastCriticalSectionClass::LockClass lock(ObjectPoolCS);

	WWASSERT(obj != nullptr);
	*(T**)(obj) = FreeListHead;		// Link to the Head
	FreeListHead = obj;					// Set the Head
	FreeObjectCount++;
}


template<class T, int BLOCK_SIZE>
void * AutoPoolClass<T,BLOCK_SIZE>::operator new( size_t size )
{
	WWASSERT(size == sizeof(T));
	return (void *)(Allocator.Allocate_Object_Memory());
}


template<class T, int BLOCK_SIZE>
void AutoPoolClass<T,BLOCK_SIZE>::operator delete( void * memory )
{
	if ( memory == nullptr ) return;
	Allocator.Free_Object_Memory((T*)memory);
}
