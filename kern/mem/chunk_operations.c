/*
 * chunk_operations.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include <kern/trap/fault_handler.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/proc/user_environment.h>
#include "kheap.h"
#include "memory_manager.h"
#include <inc/queue.h>
#include <kern/cpu/cpu.h>

// extern void inctst();

/******************************/
/*[1] RAM CHUNKS MANIPULATION */
/******************************/

//===============================
// 1) CUT-PASTE PAGES IN RAM:
//===============================
// This function should cut-paste the given number of pages from source_va to dest_va on the given page_directory
//	If the page table at any destination page in the range is not exist, it should create it
//	If ANY of the destination pages exists, deny the entire process and return -1. Otherwise, cut-paste the number of pages and return 0
//	ALL 12 permission bits of the destination should be TYPICAL to those of the source
//	The given addresses may be not aligned on 4 KB
int cut_paste_pages(uint32 *page_directory, uint32 source_va, uint32 dest_va, uint32 num_of_pages)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("cut_paste_pages() is not implemented yet...!!");
}

//===============================
// 2) COPY-PASTE RANGE IN RAM:
//===============================
// This function should copy-paste the given size from source_va to dest_va on the given page_directory
//	Ranges DO NOT overlapped.
//	If ANY of the destination pages exists with READ ONLY permission, deny the entire process and return -1.
//	If the page table at any destination page in the range is not exist, it should create it
//	If ANY of the destination pages doesn't exist, create it with the following permissions then copy.
//	Otherwise, just copy!
//		1. WRITABLE permission
//		2. USER/SUPERVISOR permission must be SAME as the one of the source
//	The given range(s) may be not aligned on 4 KB
int copy_paste_chunk(uint32 *page_directory, uint32 source_va, uint32 dest_va, uint32 size)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("copy_paste_chunk() is not implemented yet...!!");
}

//===============================
// 3) SHARE RANGE IN RAM:
//===============================
// This function should share the given size from source_va to dest_va on the given page_directory
//	Ranges DO NOT overlapped.
//	It should set the permissions of the second range by the given perms
//	If ANY of the destination pages exists, deny the entire process and return -1.
//	Otherwise, share the required range and return 0
//	During the share process:
//		1. If the page table at any destination page in the range is not exist, it should create it
//	The given range(s) may be not aligned on 4 KB
int share_chunk(uint32 *page_directory, uint32 source_va, uint32 dest_va, uint32 size, uint32 perms)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("share_chunk() is not implemented yet...!!");
}

//===============================
// 4) ALLOCATE CHUNK IN RAM:
//===============================
// This function should allocate the given virtual range [<va>, <va> + <size>) in the given address space  <page_directory> with the given permissions <perms>.
//	If ANY of the destination pages exists, deny the entire process and return -1. Otherwise, allocate the required range and return 0
//	If the page table at any destination page in the range is not exist, it should create it
//	Allocation should be aligned on page boundary. However, the given range may be not aligned.
int allocate_chunk(uint32 *page_directory, uint32 va, uint32 size, uint32 perms)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("allocate_chunk() is not implemented yet...!!");
}

//=====================================
// 5) CALCULATE FREE SPACE:
//=====================================
// It should count the number of free pages in the given range [va1, va2)
//(i.e. number of pages that are not mapped).
// Addresses may not be aligned on page boundaries
uint32 calculate_free_space(uint32 *page_directory, uint32 sva, uint32 eva)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("calculate_free_space() is not implemented yet...!!");
}

//=====================================
// 6) CALCULATE ALLOCATED SPACE:
//=====================================
void calculate_allocated_space(uint32 *page_directory, uint32 sva, uint32 eva, uint32 *num_tables, uint32 *num_pages)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("calculate_allocated_space() is not implemented yet...!!");
}

//=====================================
// 7) CALCULATE REQUIRED FRAMES IN RAM:
//=====================================
// This function should calculate the required number of pages for allocating and mapping the given range [start va, start va + size) (either for the pages themselves or for the page tables required for mapping)
//	Pages and/or page tables that are already exist in the range SHOULD NOT be counted.
//	The given range(s) may be not aligned on 4 KB
uint32 calculate_required_frames(uint32 *page_directory, uint32 sva, uint32 size)
{
	// TODO: PRACTICE: fill this function.
	// Comment the following line
	panic("calculate_required_frames() is not implemented yet...!!");
}

//=================================================================================//
//===========================END RAM CHUNKS MANIPULATION ==========================//
//=================================================================================//

/*******************************/
/*[2] USER CHUNKS MANIPULATION */
/*******************************/

//======================================================
/// functions used for USER HEAP (malloc, free, ...)
//======================================================

//=====================================
/* DYNAMIC ALLOCATOR SYSTEM CALLS */
//=====================================
void *sys_sbrk(int numOfPages)
{
	/* numOfPages > 0: move the segment break of the current user program to increase the size of its heap
	 * 				by the given number of pages. You should allocate NOTHING,
	 * 				and returns the address of the previous break (i.e. the beginning of newly mapped memory).
	 * numOfPages = 0: just return the current position of the segment break
	 *
	 * NOTES:
	 * 	1) As in real OS, allocate pages lazily. While sbrk moves the segment break, pages are not allocated
	 * 		until the user program actually tries to access data in its heap (i.e. will be allocated via the fault handler).
	 * 	2) Allocating additional pages for a process� heap will fail if, for example, the free frames are exhausted
	 * 		or the break exceed the limit of the dynamic allocator. If sys_sbrk fails, the net effect should
	 * 		be that sys_sbrk returns (void*) -1 and that the segment break and the process heap are unaffected.
	 * 		You might have to undo any operations you have done so far in this case.
	 */

	struct Env *env = get_cpu_proc(); // the current running Environment to adjust its break limit

	panic("not implemented function");
	//====================================================
}

//=====================================
// 1) ALLOCATE USER MEMORY:
//=====================================
void allocate_user_mem(struct Env *e, uint32 virtual_address, uint32 size)
{
	// TODO: [PROJECT'26.IM#2] USER HEAP - [4] allocate_user_mem
	// Your code is here
	// Comment the following line
	// panic("allocate_user_mem() is not implemented yet...!!");

	if (e == NULL || size == 0 ||
		virtual_address < USER_HEAP_START || virtual_address > USER_HEAP_MAX ||
		size > USER_HEAP_MAX - virtual_address)
		return;

	uint32 B_va = ROUNDDOWN(virtual_address, PAGE_SIZE);
	uint32 B_end = ROUNDUP(virtual_address + size, PAGE_SIZE);

	while (B_va < B_end)
	{
		uint32 *ptr_page_table = NULL;
		// lw el page table msh mawgoda get_page_table hayragaa NULL.
		get_page_table(e->env_page_directory, B_va, &ptr_page_table);
		if (ptr_page_table == NULL)
		{
			// create_page_table byrbot el-page table bel directory w bysfrha.
			ptr_page_table = create_page_table(e->env_page_directory, B_va);
		}
		// bn3ml mark lel page bas. el frame wl page file yet3emelo lma yhsal page fault.
		ptr_page_table[PTX(B_va)] |= PERM_UHPAGE;

		B_va += PAGE_SIZE;
	}
}

//=====================================
// 2) FREE USER MEMORY:
//=====================================
void free_user_mem(struct Env *e, uint32 virtual_address, uint32 size)
{
	// TODO: [PROJECT'26.IM#2] USER HEAP - [6] free_user_mem
	// Your code is here
	// Comment the following line
	// panic("free_user_mem() is not implemented yet...!!");

	if (e == NULL || size == 0 ||
		virtual_address < USER_HEAP_START || virtual_address > USER_HEAP_MAX ||
		size > USER_HEAP_MAX - virtual_address)
		return;

	uint32 Basbosa_start = ROUNDDOWN(virtual_address, PAGE_SIZE);
	uint32 Basbosa_end = ROUNDUP(virtual_address + size, PAGE_SIZE);

	// unmark the pages w remove them mn el page file.
	for (uint32 va = Basbosa_start; va < Basbosa_end; va += PAGE_SIZE)
	{
		uint32 *ptr_page_table = NULL;
		get_page_table(e->env_page_directory, va, &ptr_page_table);
		if (ptr_page_table != NULL)
		{
			ptr_page_table[PTX(va)] &= ~PERM_UHPAGE;
		}
		pf_remove_env_page(e, va);
	}

	// remove el pages eli fel active list.
	struct WorkingSetElement *wse = NULL;
	LIST_FOREACH(wse, &(e->page_WS_active_list), WorkingSetElement)
	{
		uint32 wva = ROUNDDOWN(wse->virtual_address, PAGE_SIZE);
		if (wva >= Basbosa_start && wva < Basbosa_end)
		{
			unmap_frame(e->env_page_directory, wva);
			if (e->page_last_WS_element == wse)
				e->page_last_WS_element = LIST_NEXT(wse);
			LIST_REMOVE(&(e->page_WS_active_list), wse);
			kfree(wse);
		}
	}

	// remove el pages eli fel second list.
	LIST_FOREACH(wse, &(e->page_WS_second_list), WorkingSetElement)
	{
		uint32 wva = wse->virtual_address;
		if (wva >= Basbosa_start && wva < Basbosa_end)
		{
			unmap_frame(e->env_page_directory, wva);
			LIST_REMOVE(&(e->page_WS_second_list), wse);
			kfree(wse);
		}
	}

	// lw shaghalin LRU lazem n-refill the active list from the second list after removing the range.
	if (isPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX))
	{
		while (LIST_SIZE(&(e->page_WS_active_list)) < e->page_WS_max_size)
		{
			wse = LIST_FIRST(&(e->page_WS_second_list));
			if (wse == NULL)
				break;

			LIST_REMOVE(&(e->page_WS_second_list), wse);
			LIST_INSERT_TAIL(&(e->page_WS_active_list), wse);
			pt_set_page_permissions(e->env_page_directory, wse->virtual_address, PERM_PRESENT, 0);
		}
	}

	// fix pointer btaa last WS element
	if (LIST_SIZE(&(e->page_WS_active_list)) + LIST_SIZE(&(e->page_WS_second_list)) < e->page_WS_max_size)
		e->page_last_WS_element = NULL;
	else if (e->page_last_WS_element == NULL)
		e->page_last_WS_element = LIST_FIRST(&(e->page_WS_active_list));
}

//=====================================
// 4) FREE USER MEMORY (BUFFERING):
//=====================================
void __free_user_mem_with_buffering(struct Env *e, uint32 virtual_address, uint32 size)
{
	// your code is here, remove the panic and write your code
	panic("__free_user_mem_with_buffering() is not implemented yet...!!");
}

//=====================================
// 3) MOVE USER MEMORY:
//=====================================
void move_user_mem(struct Env *e, uint32 src_virtual_address, uint32 dst_virtual_address, uint32 size)
{
	panic("move_user_mem() is not implemented yet...!!");
}

//=================================================================================//
//========================== END USER CHUNKS MANIPULATION =========================//
//=================================================================================//
