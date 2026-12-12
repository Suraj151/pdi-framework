/****************************** Event Service *********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#include "EventUtil.h"
#include <interface/pdi/threading/iMutex.h>

/**
 * @brief Constructor for the EventUtil class.
 *
 * Initializes the EventUtil object and sets default values for internal state.
 */
EventUtil::EventUtil() : m_last_event(EVENT_NAME_MAX),
                         m_last_event_millis(0),
                         m_util(nullptr),
                         m_next_listener_id(1)
#ifdef ENABLE_CONTEXTUAL_EXECUTION
                         , m_lock(nullptr)
#endif
{
}

/**
 * @brief Destructor for the EventUtil class.
 *
 * Cleans up resources used by the EventUtil object.
 */
EventUtil::~EventUtil()
{
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  pdiutil::safe_delete(m_lock);
#endif
}

/**
 * @brief Initializes the EventUtil object with a utility interface.
 *
 * This method sets the utility interface to be used for event handling.
 *
 * @param _iutil Pointer to an iUtilityInterface implementation.
 */
void EventUtil::begin(iUtilityInterface *_iutil)
{
  m_util = _iutil;
}

#ifdef ENABLE_CONTEXTUAL_EXECUTION
/**
 * @brief Makes this resource's lock now, before any task can race to make it.
 */
void EventUtil::initLock()
{
  PDI_LOCK_INIT(m_lock);
}
#endif

/**
 * @brief Adds an event listener for a specific event.
 * @param _event The name of the event to listen for.
 * @param _handler The callback function to execute when the event is triggered.
 * @return The listener id to remove it by, EVENT_LISTENER_ID_INVALID if it was not added.
 */
int16_t EventUtil::add_event_listener(event_name_t _event, CallBackVoidPointerArgFn _handler)
{
  PDI_LOCK_GUARD(m_lock);
  int16_t _id = this->m_next_listener_id;

  this->m_next_listener_id = (_id >= MAX_EVENT_LISTENER_ID) ? 1 : (int16_t)(_id + 1);

  // a released slot keeps its callable until something takes the slot over,
  // so nothing is destroyed while a dispatch is still running it
  for (uint16_t i = 0; i < this->m_event_listeners.size(); i++)
  {
    if (EVENT_NAME_MAX == this->m_event_listeners[i]._event)
    {
      this->m_event_listeners[i]._event = _event;
      this->m_event_listeners[i]._event_handler = _handler;
      this->m_event_listeners[i]._id = _id;
      return _id;
    }
  }

  if (this->m_event_listeners.size() < MAX_EVENT_LISTENERS)
  {
    event_listener_t _new_event;
    _new_event._event = _event;
    _new_event._event_handler = _handler;
    _new_event._id = _id;
    this->m_event_listeners.push_back(_new_event);
    return _id;
  }

  return EVENT_LISTENER_ID_INVALID;
}

/**
 * @brief Drops the listener the given id names, so a listener registered once
 *        can be taken back without disturbing anything else on the event.
 * @return True if a listener was found and removed.
 */
bool EventUtil::remove_event_listener(int16_t _id)
{
  if (EVENT_LISTENER_ID_INVALID == _id)
  {
    return false;
  }

  PDI_LOCK_GUARD(m_lock);
  for (uint16_t i = 0; i < this->m_event_listeners.size(); i++)
  {
    if (this->m_event_listeners[i]._id == _id)
    {
      this->m_event_listeners[i]._event = EVENT_NAME_MAX;
      this->m_event_listeners[i]._id = EVENT_LISTENER_ID_INVALID;
      return true;
    }
  }

  return false;
}

/**
 * @brief Executes all listeners for a specific event.
 *
 * Triggers the callback functions associated with the specified event and passes
 * an optional argument to the handlers.
 *
 * @param _event The name of the event to execute.
 * @param _arg Optional argument to pass to the event handlers.
 */
void EventUtil::execute_event(event_name_t _event, void *_arg)
{
#ifndef ENABLE_CONTEXTUAL_EXECUTION
  // events are dispatched from sdk callbacks, so this log path is left out
  // when scheduling is enabled to keep those contexts off the logger
  if (nullptr != m_util)
  {
    char content[25];
    memset(content, 0, 25);
    __sprintf(content, "\ne:%d\n", (int)_event);
    m_util->log(INFO_LOG, content);
  }
#endif

  pdiutil::vector<CallBackVoidPointerArgFn> _handlers;
  {
    PDI_LOCK_GUARD(m_lock);
    for (uint16_t i = 0; i < this->m_event_listeners.size(); i++)
    {
      if (this->m_event_listeners[i]._event == _event && this->m_event_listeners[i]._event_handler)
      {
        _handlers.push_back(this->m_event_listeners[i]._event_handler);
      }
    }
  }

  for (uint16_t i = 0; i < _handlers.size(); i++)
  {
    _handlers[i](_arg);
  }
}

/**
 * @brief Global instance of the EventUtil class.
 *
 * This instance is used throughout the PDI stack for managing and executing events.
 */
EventUtil __utl_event;
