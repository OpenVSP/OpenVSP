//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "MainThreadIDMgr.h"
#include <thread>


MainThreadIDMgrSingleton::MainThreadIDMgrSingleton()
{
    m_MainThreadID = std::this_thread::get_id();
}

bool MainThreadIDMgrSingleton::IsCurrentThreadMain() const
{
    return m_MainThreadID == std::this_thread::get_id();
}
