//
// Created by Kamil Majchrzak on 04/07/2025.
//

#ifndef ISUBJECT_H
#define ISUBJECT_H
#include "IObserver.h"
#include <vector>

class IObserver;

class ISubject {
    public:
    virtual ~ISubject() {}
    virtual void notify() = 0;
    virtual void addObserver(IObserver* observer) = 0;
    virtual void removeObserver(IObserver* observer) = 0;
};

#endif //ISUBJECT_H
