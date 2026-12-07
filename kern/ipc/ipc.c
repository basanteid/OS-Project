/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include <kern/ipc/ipc.h>
#include <kern/mem/kheap.h>
#include <inc/error.h>
#include <kern/conc/kspinlock.h>
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
/******************************************************************************/
// [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
//=============================
// [1] Allocate MailboxHandle:
//=============================
// Allocate MailboxHandle object from the local storage of the given env
// Return:
//	a) if found: new MailboxHandle object
//	b) else: NULL
struct kspinlock mailbox_list_lk;
int is_lk_mailbox_list_init = 0;
struct MailboxHandle *allocate_mailbox_handle(struct Env *e)
{
	struct MailboxHandle *handle = LIST_FIRST(&(e->__fmbhl__));
	if (handle == NULL)
		return NULL;
	LIST_REMOVE(&(e->__fmbhl__), handle);
	return handle;
}
//===========================
// [2] Free MailboxHandle:
//===========================
// Free MailboxHandle object by adding it to the local storage of the given env
void free_mailbox_handle(struct Env *e, struct MailboxHandle *mailboxHandle)
{
	if (mailboxHandle == NULL)
		return;
	memset(mailboxHandle, 0, sizeof(struct MailboxHandle));
	LIST_INSERT_HEAD(&(e->__fmbhl__), mailboxHandle);
}
/******************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//

/**********************/
/*Kernel IPC Functions*/
/**********************/
int ipc_create_env_mailbox(struct Env *e, uint32 mailboxSize)
{
	// [PROJECT'26.IM#4] IPC#1 - [2] ipc_create_env_mailbox
	// Your code is here

	struct Mailbox *elMailBocs = kmalloc(sizeof(struct Mailbox));
	if (elMailBocs == NULL)
		return E_NO_MEM;

	elMailBocs->ownerID = e->env_id;
	elMailBocs->name[0] = '\0';
	elMailBocs->msgsCnt = 0;
	elMailBocs->msgsMaxCnt = mailboxSize;
	LIST_INIT(&elMailBocs->messages);
	memset(elMailBocs->senders, 0, MB_MAX_SENDERS * sizeof(uint32));
	memset(elMailBocs->receivers, 0, MB_MAX_RECEIVERS * sizeof(uint32));
	init_channel(&elMailBocs->blockedSenders, "mb_senders");
	init_channel(&elMailBocs->blockedReceivers, "mb_receivers");
	init_kspinlock(&elMailBocs->lk, "mb_lock");

	e->myMailBox = elMailBocs;

	// Comment the following line
	// warn("Not Implemented Yet!");

	// Note: this function already called in initialize_environment(...)
	return 0;
}

int ipc_delete_env_mailbox(struct Env *e)
{
	// [PROJECT'26.IM#4] IPC#1 - [3] ipc_delete_env_mailbox
	// Your code is here

	struct Mailbox *mb = e->myMailBox;
	if (mb == NULL)
		return E_MB_NOT_EXIST;

	acquire_kspinlock(&mb->lk);

	struct Message *msg;
	LIST_FOREACH(msg, &mb->messages, Message)
	{
		LIST_REMOVE(&mb->messages, msg);
		kfree(msg);
	}

	struct Env *blocked_process;
	LIST_FOREACH(blocked_process, &mb->blockedSenders.queue, Env)
	{
		struct Message *inv_msg = kmalloc(sizeof(struct Message));
		if (inv_msg != NULL)
		{
			inv_msg->senderID = e->env_id;
			inv_msg->receiverID = blocked_process->env_id;
			inv_msg->type = MSG_SEND_INV_MB;
			inv_msg->length = 0;
			acquire_kspinlock(&blocked_process->myMailBox->lk);
			LIST_INSERT_TAIL(&blocked_process->myMailBox->messages, inv_msg);
			blocked_process->myMailBox->msgsCnt++;
			release_kspinlock(&blocked_process->myMailBox->lk);
		}
	}

	wakeup_all(&mb->blockedSenders);

	mb->name[0] = '\0';
	mb->msgsCnt = 0;
	mb->ownerID = 0;
	mb->msgsMaxCnt = 0;
	memset(mb->senders, 0, sizeof(mb->senders));
	memset(mb->receivers, 0, sizeof(mb->receivers));

	release_kspinlock(&mb->lk);

	kfree(mb);
	e->myMailBox = NULL;
	return 0;

	// Comment the following line
	// panic("ipc_delete_env_mailbox() is not implemented yet...!!");
}

int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb, uint8 connectType)
{
	struct Env *myEnv = get_cpu_proc();
	// get the original handle address
	uint32 real_handle_address = mailboxHandle | 0x80000000;
	struct MailboxHandle *cur_handle;
	acquire_kspinlock(&myEnv->mailboxHandles.handleslock);
	// looking for the handle in the cur env
	cur_handle = LIST_FIRST(&myEnv->mailboxHandles.mailbox_handles_list);
	while (cur_handle != NULL)
	{
		if ((uint32)cur_handle == real_handle_address)
			break;
		cur_handle = LIST_NEXT(cur_handle);
	}
	// handle exists or not
	if (cur_handle == NULL)
	{
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		return E_MB_NOT_EXIST;
	}
	// get the stored mailbox address in the handle
	uint32 address = cur_handle->mailboxVA;
	struct Mailbox *temp = (struct Mailbox *)address;
	*mb = temp;
	release_kspinlock(&myEnv->mailboxHandles.handleslock);

	// Is the current env is an owner
	if (connectType == MB_OWNER)
	{
		if ((*mb)->ownerID != myEnv->env_id)
			return E_MB_INV_OWNER;
	}
	else if (connectType == MB_SENDER)
	{
		// connected as a sender
		if ((*mb)->ownerID == myEnv->env_id)
			return 0;
		acquire_kspinlock(&(*mb)->lk);
		int found = 0;
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if ((*mb)->senders[i] == myEnv->env_id)
			{
				found = 1;
				break;
			}
		}
		release_kspinlock(&(*mb)->lk);
		if (found == 0)
			return E_MB_INV_REQUEST;
	}
	else if (connectType == MB_RECEIVER)
	{
		// connected as a receiver
		if ((*mb)->ownerID == myEnv->env_id)
			return 0;
		acquire_kspinlock(&(*mb)->lk);
		int found = 0;
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if ((*mb)->receivers[i] == myEnv->env_id)
			{
				found = 1;
				break;
			}
		}
		release_kspinlock(&(*mb)->lk);
		if (found == 0)
			return E_MB_INV_REQUEST;
	}
	else
		return E_MB_INV_REQUEST;
	return 0;
}

/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	// [PROJECT'26.IM#4] IPC#1 - [5] sys_ipc_send
	// Your code is here

	struct Mailbox *mb = NULL;
	if (destMailboxHandle == 0)
	{
		struct Env *dest;
		// if error raised while testing - try `|| dest->myMailBox == NULL`
		if (envid2env(msg->receiverID, &dest, 0) < 0)
			return E_MB_NOT_EXIST;
		mb = dest->myMailBox;
	}
	else
	{
		if (ipc_get_mailbox(destMailboxHandle, &mb, MB_SENDER) < 0)
			return E_MB_NOT_EXIST;
		bool found = 0;
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (mb->senders[i] == msg->senderID)
			{
				found = 1;
				break;
			}
		}
		if (!found)
			return E_MB_INV_REQUEST;
	}

	acquire_kspinlock(&mb->lk);

	while (mb->msgsCnt >= mb->msgsMaxCnt)
		sleep(&mb->blockedSenders, &mb->lk);

	struct Message *kernel_msg = kmalloc(sizeof(struct Message));
	if (kernel_msg == NULL)
		return E_NO_MEM;
	kernel_msg->senderID = msg->senderID;
	kernel_msg->receiverID = msg->receiverID;
	kernel_msg->type = msg->type;
	if (msg->type == MSG_DATA)
	{
		kernel_msg->length = msg->length;
		memcpy(kernel_msg->data, msg->data, msg->length);
	}
	else
		kernel_msg->length = 0;

	LIST_INSERT_TAIL(&mb->messages, kernel_msg);
	mb->msgsCnt++;
	wakeup_one(&mb->blockedReceivers);

	release_kspinlock(&mb->lk);
	return 0;

	// Comment the following line
	// panic("sys_ipc_send() is not implemented yet...!!");
}

int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	// [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	// Your code is here

	struct Mailbox *mb = NULL;
	if (srcMailboxHandle == 0)
	{
		struct Env *src = get_cpu_proc();
		mb = src->myMailBox;
	}
	else
	{
		if (ipc_get_mailbox(srcMailboxHandle, &mb, MB_RECEIVER) < 0)
			return E_MB_NOT_EXIST;
		bool found = 0;
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (mb->receivers[i] == msg->receiverID)
			{
				found = 1;
				break;
			}
		}
		if (!found)
			return E_MB_INV_REQUEST;
	}

	acquire_kspinlock(&mb->lk);

	while (mb->msgsCnt == 0)
		sleep(&mb->blockedReceivers, &mb->lk);

	struct Message *kernel_msg = LIST_FIRST(&mb->messages);
	LIST_REMOVE(&mb->messages, kernel_msg);
	mb->msgsCnt--;

	if (mb->msgsCnt == 0)
		wakeup_all(&mb->blockedSenders);
	else
		wakeup_one(&mb->blockedReceivers);

	release_kspinlock(&mb->lk);

	msg->senderID = kernel_msg->senderID;
	msg->receiverID = kernel_msg->receiverID;
	msg->type = kernel_msg->type;
	if (kernel_msg->type == MSG_DATA)
	{
		msg->length = kernel_msg->length;
		memcpy(msg->data, kernel_msg->data, kernel_msg->length);
	}
	else
		msg->length = 0;

	kfree(kernel_msg);
	return 0;

	// Comment the following line
	// panic("sys_ipc_receive() is not implemented yet...!!");
}

int sys_ipc_create_mailbox(char *mailboxName)
{
	// initilization the mailbox list lock
	if (is_lk_mailbox_list_init == 0)
	{
		init_kspinlock(&mailbox_list_lk, "mailbox_list_lk");
		is_lk_mailbox_list_init = 1;
	}
	// allocation:
	struct Env *myEnv = get_cpu_proc();
	struct Mailbox *cur_mailbox;
	// checking on the received name suitability before using it
	if (mailboxName == NULL || mailboxName[0] == '\0' || strlen(mailboxName) >= NAMELEN)
		return E_MB_OPER_FAILED;

	acquire_kspinlock(&mailbox_list_lk);
	// checking it the name is taken
	cur_mailbox = LIST_FIRST(&mailbox_list);
	while (cur_mailbox != NULL)
	{
		if (strcmp(cur_mailbox->name, mailboxName) == 0 && cur_mailbox->ownerID == myEnv->env_id)
		{
			release_kspinlock(&mailbox_list_lk);
			return E_MB_EXIST;
		}
		cur_mailbox = LIST_NEXT(cur_mailbox);
	}

	// checking if the mailbox list is full or not
	if (LIST_SIZE(&mailbox_list) >= MB_MAX_LIST_SIZE)
	{
		release_kspinlock(&mailbox_list_lk);
		return E_MB_LIST_FULL;
	}
	acquire_kspinlock(&myEnv->mailboxHandles.handleslock);
	// checking if the handle mailbox list is full or not
	if (LIST_SIZE(&myEnv->mailboxHandles.mailbox_handles_list) >= MB_MAX_HANDLES)
	{
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_HANDLES_FULL;
	}

	// allocate the new handle to the current env
	struct MailboxHandle *cur_handle = allocate_mailbox_handle(myEnv);
	if (cur_handle == NULL)
	{
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_HANDLES_FULL;
	}
	// store the mailbox in the memory
	cur_mailbox = kmalloc(sizeof(struct Mailbox));
	if (cur_mailbox == NULL)
	{
		free_mailbox_handle(myEnv, cur_handle);
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&mailbox_list_lk);
		return E_NO_MEM;
	}

	// mailbox initialization:
	cur_mailbox->ownerID = myEnv->env_id;
	int i = 0;
	while (mailboxName[i] != '\0')
	{
		cur_mailbox->name[i] = mailboxName[i];
		i++;
	}
	cur_mailbox->name[i] = '\0';
	cur_mailbox->msgsCnt = 0;
	cur_mailbox->msgsMaxCnt = MB_MAX_MESSAGES;
	LIST_INIT(&cur_mailbox->messages);
	memset(cur_mailbox->senders, 0, MB_MAX_SENDERS * sizeof(uint32));
	memset(cur_mailbox->receivers, 0, MB_MAX_RECEIVERS * sizeof(uint32));
	// accorrding to the complete_environment_initialization func in user_enviroment.c
	init_channel(&cur_mailbox->blockedSenders, "mb_senders");
	init_channel(&cur_mailbox->blockedReceivers, "mb_receivers");
	init_kspinlock(&cur_mailbox->lk, cur_mailbox->name);

	// mailbox handle initialization:
	cur_handle->mailboxVA = (uint32)cur_mailbox;
	cur_handle->connectionType = MB_OWNER;
	LIST_INSERT_HEAD(&mailbox_list, cur_mailbox);
	LIST_INSERT_HEAD(&myEnv->mailboxHandles.mailbox_handles_list, cur_handle);
	release_kspinlock(&myEnv->mailboxHandles.handleslock);
	release_kspinlock(&mailbox_list_lk);
	return ((uint32)cur_handle) & 0x7FFFFFFF;
}
int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	struct Mailbox *cur_mailbox;
	acquire_kspinlock(&mailbox_list_lk);
	// checking if it's a valid handle with a valid connection type + assign the mailbox
	int rtrn = ipc_get_mailbox(mailboxHandle, &cur_mailbox, MB_OWNER);
	if (rtrn == 0)
	{
		acquire_kspinlock(&cur_mailbox->lk);
		// delete messages in this mailbox
		struct Message *cur_msg = LIST_FIRST(&cur_mailbox->messages);
		while (cur_msg != NULL)
		{
			struct Message *next_msg = LIST_NEXT(cur_msg);
			LIST_REMOVE(&cur_mailbox->messages, cur_msg);
			kfree(cur_msg);
			cur_msg = next_msg;
		}
		cur_mailbox->msgsCnt = 0;
		// unregistering the handles of senders and recievers that connected this mailbox
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (cur_mailbox->senders[i] == 0)
				continue; // if it's empty
			struct Env *connected_env;
			// getting the env by the id
			int ret = envid2env(cur_mailbox->senders[i], &connected_env, 0);
			if (ret != 0)
				continue;
			acquire_kspinlock(&connected_env->mailboxHandles.handleslock);
			struct MailboxHandle *cur_handle = LIST_FIRST(&connected_env->mailboxHandles.mailbox_handles_list);
			while (cur_handle != NULL)
			{
				if (cur_handle->mailboxVA == (uint32)cur_mailbox)
				{
					LIST_REMOVE(&connected_env->mailboxHandles.mailbox_handles_list, cur_handle);
					free_mailbox_handle(connected_env, cur_handle);
					break;
				}
				cur_handle = LIST_NEXT(cur_handle);
			}
			release_kspinlock(&connected_env->mailboxHandles.handleslock);
		}
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (cur_mailbox->receivers[i] == 0)
				continue;
			struct Env *connected_env;
			int ret = envid2env(cur_mailbox->receivers[i], &connected_env, 0);
			if (ret != 0)
				continue;
			acquire_kspinlock(&connected_env->mailboxHandles.handleslock);
			struct MailboxHandle *cur_handle = LIST_FIRST(&connected_env->mailboxHandles.mailbox_handles_list);
			while (cur_handle != NULL)
			{
				if (cur_handle->mailboxVA == (uint32)cur_mailbox)
				{
					LIST_REMOVE(&connected_env->mailboxHandles.mailbox_handles_list, cur_handle);
					free_mailbox_handle(connected_env, cur_handle);
					break;
				}
				cur_handle = LIST_NEXT(cur_handle);
			}
			release_kspinlock(&connected_env->mailboxHandles.handleslock);
		}
		struct Env *blocked_env;
		// msgs for the sleeping env
		LIST_FOREACH(blocked_env, &cur_mailbox->blockedSenders.queue, Env)
		{
			// checking if there is a mailbox address to this sleeping env
			if (blocked_env->myMailBox == NULL)
				continue;
			else
			{
				struct Mailbox *local_mb = blocked_env->myMailBox;
				struct Message *invalid_msg = kmalloc(sizeof(struct Message));
				if (invalid_msg == NULL)
					continue; // couldn't allocate memory for the message
				// fill message info
				invalid_msg->senderID = cur_mailbox->ownerID;
				invalid_msg->receiverID = blocked_env->env_id;
				invalid_msg->type = MSG_SEND_INV_MB;
				invalid_msg->length = 0;
				acquire_kspinlock(&local_mb->lk);
				LIST_INSERT_TAIL(&local_mb->messages, invalid_msg);
				local_mb->msgsCnt++;
				release_kspinlock(&local_mb->lk);
			}
		}
		LIST_FOREACH(blocked_env, &cur_mailbox->blockedReceivers.queue, Env)
		{
			if (blocked_env->myMailBox == NULL)
				continue;
			else
			{
				struct Mailbox *local_mb = blocked_env->myMailBox;
				struct Message *invalid_msg = kmalloc(sizeof(struct Message));
				if (invalid_msg == NULL)
					continue;
				invalid_msg->senderID = cur_mailbox->ownerID;
				invalid_msg->receiverID = blocked_env->env_id;
				invalid_msg->type = MSG_RCV_INV_MB;
				invalid_msg->length = 0;
				acquire_kspinlock(&local_mb->lk);
				LIST_INSERT_TAIL(&local_mb->messages, invalid_msg);
				local_mb->msgsCnt++;
				release_kspinlock(&local_mb->lk);
			}
		}

		struct Env *myEnv = get_cpu_proc();
		// wakeup all the blocked
		wakeup_all(&cur_mailbox->blockedSenders);
		wakeup_all(&cur_mailbox->blockedReceivers);
		acquire_kspinlock(&myEnv->mailboxHandles.handleslock);
		// delete the handle of owner
		struct MailboxHandle *owner_handle = LIST_FIRST(&myEnv->mailboxHandles.mailbox_handles_list);
		while (owner_handle != NULL)
		{
			if (owner_handle->mailboxVA == (uint32)cur_mailbox)
			{
				LIST_REMOVE(&myEnv->mailboxHandles.mailbox_handles_list, owner_handle);
				free_mailbox_handle(myEnv, owner_handle);
				break;
			}
			owner_handle = LIST_NEXT(owner_handle);
		}
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		// remove it from the mailbox list
		LIST_REMOVE(&mailbox_list, cur_mailbox);

		// reset the info
		cur_mailbox->ownerID = 0;
		cur_mailbox->name[0] = '\0';
		memset(cur_mailbox->senders, 0, MB_MAX_SENDERS * sizeof(uint32));
		memset(cur_mailbox->receivers, 0, MB_MAX_RECEIVERS * sizeof(uint32));
		release_kspinlock(&cur_mailbox->lk);
		kfree(cur_mailbox);
		release_kspinlock(&mailbox_list_lk);
		return 0;
	}
	else
	{
		// if the get mailbox failed
		release_kspinlock(&mailbox_list_lk);
		return rtrn;
	}
}
int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	struct Env *myEnv = get_cpu_proc();
	struct Mailbox *cur_mailbox;
	// check if the mailbox is exist or not
	if (mailboxName == NULL || mailboxName[0] == '\0')
		return E_MB_NOT_EXIST;
	acquire_kspinlock(&mailbox_list_lk);
	// looking for the mailbox
	cur_mailbox = LIST_FIRST(&mailbox_list);
	while (cur_mailbox != NULL)
	{
		if (strcmp(cur_mailbox->name, mailboxName) == 0 && cur_mailbox->ownerID == ownerID)
			break;
		cur_mailbox = LIST_NEXT(cur_mailbox);
	}
	if (cur_mailbox == NULL)
	{
		release_kspinlock(&mailbox_list_lk);
		return E_MB_NOT_EXIST;
	}
	// if the connection type is (sender or owner) type
	if (connectType != MB_SENDER && connectType != MB_RECEIVER)
	{
		release_kspinlock(&mailbox_list_lk);
		return E_MB_INV_REQUEST;
	}
	if (cur_mailbox->ownerID == myEnv->env_id)
	{
		// if the connection type is an owner type
		release_kspinlock(&mailbox_list_lk);
		return E_MB_INV_REQUEST;
	}
	else
	{
		// checking if the env is already connected
		acquire_kspinlock(&cur_mailbox->lk);
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (cur_mailbox->senders[i] == myEnv->env_id)
			{
				release_kspinlock(&cur_mailbox->lk);
				release_kspinlock(&mailbox_list_lk);
				return E_MB_ENV_CONNECTED;
			}
		}
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (cur_mailbox->receivers[i] == myEnv->env_id)
			{
				release_kspinlock(&cur_mailbox->lk);
				release_kspinlock(&mailbox_list_lk);
				return E_MB_ENV_CONNECTED;
			}
		}
	}
	// looking for a free place
	int index = -1;
	if (connectType == MB_SENDER)
	{
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (cur_mailbox->senders[i] == 0)
			{ // checking by 0 according to the intilization in create_ipc_mailbox
				cur_mailbox->senders[i] = myEnv->env_id;
				index = i;
				break;
			}
		}
	}
	else if (connectType == MB_RECEIVER)
	{
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (cur_mailbox->receivers[i] == 0)
			{
				cur_mailbox->receivers[i] = myEnv->env_id;
				index = i;
				break;
			}
		}
	}

	if (index == -1)
	{
		release_kspinlock(&cur_mailbox->lk);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_OPER_FAILED; // if the senders or receivers arrays are full
	}
	acquire_kspinlock(&myEnv->mailboxHandles.handleslock);
	// rollback if the handle list is full
	if (LIST_SIZE(&(myEnv->mailboxHandles.mailbox_handles_list)) >= MB_MAX_HANDLES)
	{
		if (connectType == MB_SENDER)
			cur_mailbox->senders[index] = 0;
		else
			cur_mailbox->receivers[index] = 0;
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&cur_mailbox->lk);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_HANDLES_FULL;
	}
	// allocate the handle to the current env
	struct MailboxHandle *cur_handle = allocate_mailbox_handle(myEnv);
	// rollback if the function allocate_mailbox_handle return null instead of a handle
	if (cur_handle == NULL)
	{
		if (connectType == MB_SENDER)
			cur_mailbox->senders[index] = 0;
		else
			cur_mailbox->receivers[index] = 0;
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&cur_mailbox->lk);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_HANDLES_FULL;
	}
	// save the info of mailbox in the handle
	cur_handle->mailboxVA = (uint32)cur_mailbox;
	cur_handle->connectionType = connectType;
	LIST_INSERT_HEAD(&myEnv->mailboxHandles.mailbox_handles_list, cur_handle);
	release_kspinlock(&myEnv->mailboxHandles.handleslock);
	release_kspinlock(&cur_mailbox->lk);
	release_kspinlock(&mailbox_list_lk);
	return ((uint32)cur_handle) & 0x7FFFFFFF;
}
int sys_ipc_disconnect(uint32 mailboxHandle)
{
	struct Env *myEnv = get_cpu_proc();
	struct Mailbox *mb;
	struct MailboxHandle *cur_handle;
	acquire_kspinlock(&mailbox_list_lk);
	acquire_kspinlock(&myEnv->mailboxHandles.handleslock);

	// looking for the handle to get the connect type
	cur_handle = LIST_FIRST(&myEnv->mailboxHandles.mailbox_handles_list);
	while (cur_handle != NULL)
	{
		// to compare it after removing the MSB
		if (((uint32)cur_handle & 0x7FFFFFFF) == mailboxHandle)
			break;
		cur_handle = LIST_NEXT(cur_handle);
	}

	// if the handle is not found
	if (cur_handle == NULL)
	{
		release_kspinlock(&myEnv->mailboxHandles.handleslock);
		release_kspinlock(&mailbox_list_lk);
		return E_MB_NOT_EXIST;
	}
	// assign the connect type
	uint8 connect_type = cur_handle->connectionType;
	release_kspinlock(&myEnv->mailboxHandles.handleslock);
	int rtrn = ipc_get_mailbox(mailboxHandle, &mb, connect_type);
	// if the get mailbox succeeded
	if (rtrn == 0)
	{
		acquire_kspinlock(&mb->lk);
		// if the connection type is owner (we can't disconnect it)
		if (connect_type == MB_OWNER)
		{
			release_kspinlock(&mb->lk);
			release_kspinlock(&mailbox_list_lk);
			return E_MB_INV_REQUEST;
		}
		else if (connect_type == MB_SENDER)
		{
			for (int i = 0; i < MB_MAX_SENDERS; i++)
			{
				if (mb->senders[i] == myEnv->env_id)
				{
					mb->senders[i] = 0; // assign it by 0 (means it's not used)
					break;
				}
			}
		}
		else if (connect_type == MB_RECEIVER)
		{
			for (int i = 0; i < MB_MAX_RECEIVERS; i++)
			{
				if (mb->receivers[i] == myEnv->env_id)
				{
					mb->receivers[i] = 0;
					break;
				}
			}
		}
		release_kspinlock(&mb->lk);
		acquire_kspinlock(&myEnv->mailboxHandles.handleslock);
		cur_handle = LIST_FIRST(&myEnv->mailboxHandles.mailbox_handles_list);
		// looking for the handle again
		//(since the handle list lock was released [may have changed]) to free it
		while (cur_handle != NULL)
		{
			if (((uint32)cur_handle & 0x7FFFFFFF) == mailboxHandle)
				break;
			cur_handle = LIST_NEXT(cur_handle);
		}
		if (cur_handle != NULL)
		{
			// remove it from handle list
			LIST_REMOVE(&myEnv->mailboxHandles.mailbox_handles_list, cur_handle);
			// free its memory
			free_mailbox_handle(myEnv, cur_handle);
			release_kspinlock(&myEnv->mailboxHandles.handleslock);
			release_kspinlock(&mailbox_list_lk);
			return 0;
		}
		else
		{
			release_kspinlock(&myEnv->mailboxHandles.handleslock);
			release_kspinlock(&mailbox_list_lk);
			return E_MB_NOT_EXIST;
		}
	}
	else
	{
		// if the get mailbox failed
		release_kspinlock(&mailbox_list_lk);
		return rtrn;
	}
}
int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	struct Mailbox *mb;
	acquire_kspinlock(&mailbox_list_lk);
	int rtrn = ipc_get_mailbox(destMailboxHandle, &mb, MB_SENDER);
	if (rtrn == 0)
	{
		int failed_count = 0; // counter of the failed scenarios to return
		uint32 envs_id[MB_MAX_RECEIVERS];
		// copy the IDs of the receivers
		acquire_kspinlock(&mb->lk);
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
			envs_id[i] = mb->receivers[i];
		release_kspinlock(&mb->lk);
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (envs_id[i] == 0)
				continue; // it's empty
			else
			{
				uint32 receiver_id = envs_id[i];
				struct Env *res_env;
				int ret_from_envid2env = envid2env(receiver_id, &res_env, 0);
				if (ret_from_envid2env != 0)
				{ // couldn't find the target env
					failed_count++;
					continue;
				}
				struct Mailbox *local_mb = res_env->myMailBox;
				if (local_mb == NULL)
				{ // there is no mailbox to this env
					failed_count++;
					continue;
				}
				struct Message *new_msg = kmalloc(sizeof(struct Message));
				if (new_msg == NULL)
				{ // couldn't allocate memory for the message
					failed_count++;
					continue;
				}
				// fill message info
				new_msg->senderID = msg->senderID;
				new_msg->receiverID = msg->receiverID;
				new_msg->type = msg->type;
				// checking message type
				if (msg->type == MSG_DATA)
				{
					new_msg->length = msg->length;
					memcpy(new_msg->data, msg->data, msg->length);
				}
				else
					new_msg->length = 0;
				// checking if there is a space in message list
				acquire_kspinlock(&local_mb->lk);
				if (local_mb->msgsCnt >= local_mb->msgsMaxCnt)
				{
					release_kspinlock(&local_mb->lk);
					kfree(new_msg);
					failed_count++;
					continue;
				}
				// put it in the list and increment the msg count
				LIST_INSERT_TAIL(&local_mb->messages, new_msg);
				local_mb->msgsCnt++;
				wakeup_one(&local_mb->blockedReceivers);
				release_kspinlock(&local_mb->lk);
			}
		}
		release_kspinlock(&mailbox_list_lk);
		return failed_count;
	}
	else
	{
		release_kspinlock(&mailbox_list_lk);
		return rtrn;
	}
}