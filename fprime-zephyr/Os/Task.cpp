// ======================================================================
// \title Os Zephyr/Task.cpp
// \brief implementation of Zephyr implementation of Os::Task
// Relevant Documentation:
// https://docs.zephyrproject.org/latest/doxygen/html/group__thread__apis.html
// https://docs.zephyrproject.org/latest/kernel/services/threads/index.html
// ======================================================================
#include <cstring>

#include <zephyr/kernel.h>
#include "Fw/Logger/Logger.hpp"
#include "Fw/Types/Assert.hpp"
#include "Os/Task.hpp"
#include "fprime-zephyr/Os/Task.hpp"



namespace Os {
namespace Zephyr {
namespace Task {
    void zephyrEntryWrapper(
            void *p1, //!< Pointer to the `ZephyrTaskHandle` of the task being started
            void *p2, //!< Unused
            void *p3 //!< Unused
        ) {
        ZephyrTaskHandle *handle = reinterpret_cast<ZephyrTaskHandle *>(p1);
        FW_ASSERT(handle != nullptr);
        FW_ASSERT(handle->m_routine != nullptr);
        // Call the task's entry point
        handle->m_routine(handle->m_routine_argument);
    }
    ZephyrTask::~ZephyrTask() {
        this->deregister(this);
    }

    void ZephyrTask::onStart() {}

    Os::TaskInterface::Status ZephyrTask::start(const Arguments& user_arguments) {
        FW_ASSERT(user_arguments.m_routine != nullptr);
        const Arguments arguments = this->prepareStart(this, user_arguments);
        size_t stack_size = static_cast<size_t>(arguments.m_stackSize);

        k_thread_stack_t *stack = k_thread_stack_alloc(stack_size, 0);
        FwSizeType priority = arguments.m_priority;

        if (stack == nullptr) {
            const Status status = Os::TaskInterface::Status::ERROR_RESOURCES;
            this->completeStart(this, status, arguments);
            return status;
        }

        // Zephyr priroties range from -16 to +14
        if (priority > 14) {
            Fw::Logger::log("Priority of %d exceeds maximum value. Setting to a priority value of 14.\n", priority);
            priority = 14;
        }

        this->m_handle.m_routine = arguments.m_routine;
        this->m_handle.m_routine_argument = arguments.m_routine_argument;
        k_tid_t tid = k_thread_create(&this->m_handle.m_task_descriptor, stack, arguments.m_stackSize, zephyrEntryWrapper, &this->m_handle, nullptr, nullptr, priority, 0, K_NO_WAIT);


#ifdef CONFIG_THREAD_NAME
        k_thread_name_set(&this->m_handle.m_task_descriptor, arguments.m_name.toChar());
#endif
        k_thread_start(tid);
        const Status status = Os::TaskInterface::Status::OP_OK;
        this->completeStart(this, status, arguments);
        return status;
    }

    Os::TaskInterface::Status ZephyrTask::join() {
        if (not this->prepareJoin(this)) {
            return Os::TaskInterface::Status::INVALID_STATE;
        }
        int join_status = k_thread_join(&this->m_handle.m_task_descriptor, K_MSEC(0));
        const Status status =
            (join_status == 0) ? Os::TaskInterface::Status::OP_OK : Os::TaskInterface::Status::JOIN_ERROR;
        this->completeJoin(this, status);
        return status;
    }

    TaskHandle* ZephyrTask::getHandle() {
        return &this->m_handle;
    }

    // Note: not implemented for Zephyr threads. Must be manually done using a mutex or other blocking construct as there
    // is no top-level pthreads support for suspend and resume.
    void ZephyrTask::suspend(Os::TaskInterface::SuspensionType suspensionType) {
        FW_ASSERT(0);
    }

    void ZephyrTask::resume() {
        FW_ASSERT(0);
    }


    Os::TaskInterface::Status ZephyrTask::_delay(const Fw::TimeInterval& interval) {
        uint32_t delay_ms = interval.getSeconds() * 1000 + interval.getUSeconds() / 1000;
        k_sleep(K_MSEC(delay_ms)); // Need better error checking
        return Os::TaskInterface::Status::OP_OK;
    }


} // end namespace Task
} // end namespace Zephyr
} // end namespace Os
