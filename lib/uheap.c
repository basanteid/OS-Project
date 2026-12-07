#include <inc/lib.h>

#define UH_IDX(va) (((uint32)(va) - USER_HEAP_START) / PAGE_SIZE)
#define UH_MAX_FREE_AREAS (NUM_OF_UHEAP_PAGES / 2 + 1)

struct UFreeArea
{
	uint32 start_va;
	uint32 num_pages;
	LIST_ENTRY(UFreeArea)
	prev_next_info;
};
LIST_HEAD(UFreeAreaList, UFreeArea);

static struct UFreeArea uh_node_pool[UH_MAX_FREE_AREAS]; // nodes bettakhed lma nhtagha bas
static uint32 uh_pool_used = 0;
static struct UFreeAreaList uh_free_areas;			// el free areas mtrateba bel adress
static struct UFreeAreaList uh_unused_nodes;		// nodes eli et-ragga3t
static uint32 uh_size_in_pages[NUM_OF_UHEAP_PAGES]; // 0 = page mesh allocated
static uint8 uh_is_buddy_page[NUM_OF_UHEAP_PAGES];	// 1 = buddy system page
static struct uspinlock uheap_lock;

static void Basbosa_uheap_init(void);
static void *uh_page_alloc(uint32 size);
static void uh_add_free_area(uint32 va, uint32 n);
static uint32 uh_page_free(uint32 va);

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
// TODO: [PROJECT'26.IM#2] USER HEAP - [0] GIVEN FUNCTION
int __firstTimeFlag = 1;
void uheap_init()
{
	if (__firstTimeFlag)
	{
		buddy_init();
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = USER_HEAP_START;
		uheapPageAllocBreak = USER_HEAP_START;
		Basbosa_uheap_init(); // Basbosa
		__firstTimeFlag = 0;
	}
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
//=================================
// [1] CREATE NEW BUDDY SPACE:
//=================================
void *create_buddy_space()
{
	// TODO: [PROJECT'26.IM#2] USER HEAP - [1] create_buddy_space
	// Your code is here
	// Comment the following line
	// panic("create_buddy_space() is not implemented yet...!!");

	acquire_uspinlock(&uheap_lock); // acquire lock
	void *va = uh_page_alloc(PAGE_SIZE);

	if (va == NULL)
	{
		release_uspinlock(&uheap_lock); // mynfaash atlaa w asib el lock maafol
		return NULL;
	}

	uh_is_buddy_page[UH_IDX(va)] = 1; // add it fel buddy pages array
	release_uspinlock(&uheap_lock);	  // release lock

	sys_allocate_user_mem((uint32)va, PAGE_SIZE); // mark UHPAGE
	return va;
}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void delete_buddy_space(void *va)
{
	// TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	// Your code is here
	// Comment the following line
	// panic("delete_buddy_space() is not implemented yet...!!");

	uint32 Basbosa_va = (uint32)va; // amlt cast w hateto f variable gded ashan man3odsh kol shwya n3ml cast
	if (Basbosa_va == 0 || Basbosa_va < USER_HEAP_START || Basbosa_va >= USER_HEAP_MAX)
		panic("delete_buddy_space: invalid address %x", Basbosa_va);

	acquire_uspinlock(&uheap_lock);			  // acquire lock
	uh_is_buddy_page[UH_IDX(Basbosa_va)] = 0; // mark it as not buddy fel buddy pages array
	uint32 Basbosa_no_of_freed_pages = uh_page_free(Basbosa_va);
	release_uspinlock(&uheap_lock); // release lock

	if (Basbosa_no_of_freed_pages == 0)
		panic("delete_buddy_space: invalid address %x", Basbosa_va);

	sys_free_user_mem(Basbosa_va, Basbosa_no_of_freed_pages * PAGE_SIZE); // unmark + WS/RAM + page file
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
//=================================
// [3] ALLOCATE SPACE IN USER HEAP:
//=================================

void *malloc(uint32 size)
{
	//==============================================================
	// DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0)
		return NULL;
	//==============================================================
	// TODO: [PROJECT'26.IM#2] USER HEAP - [3] malloc
	// Your code is here
	// Comment the following line
	// panic("malloc() is not implemented yet...!!");

	// Block Allocator (bara el lock 3ashan create_buddy_space yakhod el lock brahto)
	if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
		return alloc_block(size);

	acquire_uspinlock(&uheap_lock);
	// PAGE ALLOCATOR
	void *Basbosa_va_ptr = uh_page_alloc(size);
	release_uspinlock(&uheap_lock);

	if (Basbosa_va_ptr == NULL)
		return NULL;

	// ya kernel, ana hgazt el-range el-virtual da starting mn va_ptr w b size ROUNDUP(size, PAGE_SIZE) � saggelo 3ndk fl-Page Table.
	sys_allocate_user_mem((uint32)Basbosa_va_ptr, ROUNDUP(size, PAGE_SIZE));

	return Basbosa_va_ptr;
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void *virtual_address)
{
	// TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	// Your code is here
	// Comment the following line
	// panic("free() is not implemented yet...!!");

	uint32 Basbosa_va = (uint32)virtual_address; // amlt cast w hateto f variable gded ashan man3odsh kol shwya n3ml cast

	if (Basbosa_va == 0 || Basbosa_va < USER_HEAP_START || Basbosa_va >= USER_HEAP_MAX)
		panic("free: invalid address %x", Basbosa_va);

	// BLOCK ALLOCATOR
	if (uh_is_buddy_page[UH_IDX(Basbosa_va)])
	{
		free_block(virtual_address);
		return;
	}

	acquire_uspinlock(&uheap_lock);
	// PAGE ALLOCATOR
	uint32 Basbosa_no_of_freed_pages = uh_page_free(Basbosa_va);
	release_uspinlock(&uheap_lock);

	if (Basbosa_no_of_freed_pages == 0)
		panic("free: invalid address %x", Basbosa_va);

	sys_free_user_mem(Basbosa_va, Basbosa_no_of_freed_pages * PAGE_SIZE);
}

//=================================
// [5] ALLOCATE SHARED VARIABLE:
//=================================
void *smalloc(char *sharedVarName, uint32 size, uint8 isWritable)
{
	//==============================================================
	// DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0)
		return NULL;
	//==============================================================

	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [3] smalloc
	// Your code is here
	// Comment the following line
	// panic("smalloc() is not implemented yet...!!");

	// custom fit fe el user heap,uh_page_alloc btdawar w btreserve el makan
	// bastakhdemha hia mosh alloc_block 3ashan el shared variable lazem yebda2 3ala 7dod page(4KB)

	void *MariamVA = uh_page_alloc(size);

	if (MariamVA == NULL)
	{
		return NULL; // mafsh mkan
	}

	int elReturn = sys_create_shared_object(sharedVarName, size, isWritable, MariamVA);

	// lw el kernal failed lazm afree el mem 3shan el memory leak
	if (elReturn < 0)
	{
		uh_page_free((uint32)MariamVA);
		return NULL;
	}

	return MariamVA;
}

//========================================
// [6] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void *sget(int32 ownerEnvID, char *sharedVarName)
{
	//==============================================================
	// DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================

	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [5] sget
	// Your code is here
	// Comment the following line
	// panic("sget() is not implemented yet...!!");
	int Msz = 0;
	if (sharedVarName == NULL)
	{
		return NULL;
	}
	int MariamShareObj = sys_get_share_info(ownerEnvID, sharedVarName, &Msz);

	if (MariamShareObj == E_SHARED_MEM_NOT_EXISTS)
	{
		return NULL;
	}

	void *MariamVA = uh_page_alloc(Msz);

	if (MariamVA == NULL)
	{
		return NULL;
	}

	int elReturn = sys_get_shared_object(MariamShareObj, MariamVA);
	if (elReturn < 0)
	{
		uh_page_free((uint32)MariamVA);
		return NULL;
	}
	return MariamVA;
}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=================================
// FREE SHARED VARIABLE:
//=================================
void sfree(void *virtual_address)
{
	// TODO: [PROJECT'26.BONUS#4] EXIT #2 - [3] Free Shared Variables (sfree)
	// Your code is here
	// Comment the following line
	panic("sfree() is not implemented yet...!!");
}

/* ------------------------------------------------------------------------- *
 *                             Basbosa Helper Functions                              *
 * ------------------------------------------------------------------------- */

static void Basbosa_uheap_init()
{
	LIST_INIT(&uh_free_areas);
	LIST_INIT(&uh_unused_nodes);
	uh_pool_used = 0;
	init_uspinlock(&uheap_lock, "uheap_lock", 1);
}

static void *uh_page_alloc(uint32 size)
{
	if (size == 0)
		return NULL;

	// overflow guard (ROUNDUP momken ylef lw size kebeer awy)
	if (size > USER_HEAP_MAX - uheapPageAllocStart)
		return NULL;

	uint32 Basbosas_required_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;

	struct UFreeArea *node = NULL, *exact = NULL, *worst = NULL;
	LIST_FOREACH(node, &uh_free_areas, UFreeArea)
	{
		if (node->num_pages == Basbosas_required_pages)
		{
			exact = node;
			break;
		}
		if (node->num_pages > Basbosas_required_pages &&
			(worst == NULL || node->num_pages > worst->num_pages))
			worst = node;
	}

	uint32 va;
	if (exact != NULL)
		va = exact->start_va;
	else if (worst != NULL)
		va = worst->start_va;
	else
	{
		uint32 remaining_pages = (USER_HEAP_MAX - uheapPageAllocBreak) / PAGE_SIZE;
		if (Basbosas_required_pages > remaining_pages)
			return NULL;
		va = uheapPageAllocBreak;
	}

	// ===== commit =====
	if (exact != NULL)
	{
		LIST_REMOVE(&uh_free_areas, exact);
		LIST_INSERT_HEAD(&uh_unused_nodes, exact);
	}
	else if (worst != NULL)
	{
		worst->start_va += Basbosas_required_pages * PAGE_SIZE;
		worst->num_pages -= Basbosas_required_pages;
	}
	else
	{
		uheapPageAllocBreak += Basbosas_required_pages * PAGE_SIZE;
	}

	uh_size_in_pages[UH_IDX(va)] = Basbosas_required_pages;
	return (void *)va;
}

// add free area, merge areas eli gmb baad, nnazel el break.
static void uh_add_free_area(uint32 va, uint32 n)
{
	struct UFreeArea *Basbosa_node = LIST_FIRST(&uh_unused_nodes);
	if (Basbosa_node != NULL)
	{
		LIST_REMOVE(&uh_unused_nodes, Basbosa_node);
	}
	else
	{
		if (uh_pool_used == UH_MAX_FREE_AREAS)
			panic("user heap: out of free-area nodes");
		Basbosa_node = &uh_node_pool[uh_pool_used++];
	}
	Basbosa_node->start_va = va;
	Basbosa_node->num_pages = n;

	// sorted insert
	struct UFreeArea *pos = NULL;
	LIST_FOREACH(pos, &uh_free_areas, UFreeArea)
	{
		if (pos->start_va > va)
			break;
	}
	if (pos != NULL)
		LIST_INSERT_BEFORE(&uh_free_areas, pos, Basbosa_node);
	else
		LIST_INSERT_TAIL(&uh_free_areas, Basbosa_node);

	// merge with next
	struct UFreeArea *nxt = LIST_NEXT(Basbosa_node);
	if (nxt != NULL && Basbosa_node->start_va + Basbosa_node->num_pages * PAGE_SIZE == nxt->start_va)
	{
		Basbosa_node->num_pages += nxt->num_pages;
		LIST_REMOVE(&uh_free_areas, nxt);
		LIST_INSERT_HEAD(&uh_unused_nodes, nxt);
	}

	// merge with prev
	struct UFreeArea *prev = LIST_PREV(Basbosa_node);
	if (prev != NULL && prev->start_va + prev->num_pages * PAGE_SIZE == Basbosa_node->start_va)
	{
		prev->num_pages += Basbosa_node->num_pages;
		LIST_REMOVE(&uh_free_areas, Basbosa_node);
		LIST_INSERT_HEAD(&uh_unused_nodes, Basbosa_node);
		Basbosa_node = prev;
	}

	// lower the break
	if (Basbosa_node->start_va + Basbosa_node->num_pages * PAGE_SIZE == uheapPageAllocBreak)
	{
		uheapPageAllocBreak = Basbosa_node->start_va;
		LIST_REMOVE(&uh_free_areas, Basbosa_node);
		LIST_INSERT_HEAD(&uh_unused_nodes, Basbosa_node);
	}
}

// frees pages w returns number of freed pages. byragaa 0 if invalid
static uint32 uh_page_free(uint32 va)
{
	if (va < uheapPageAllocStart || va >= uheapPageAllocBreak)
		return 0;
	if (va % PAGE_SIZE != 0)
		return 0;

	uint32 n = uh_size_in_pages[UH_IDX(va)];
	if (n == 0)
		return 0; // msh bedayet allocation aw double free

	uh_size_in_pages[UH_IDX(va)] = 0;
	uh_add_free_area(va, n);
	return n;
}