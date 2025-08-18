//
// Created by Kamil Majchrzak on 04/07/2025.
//

#ifndef IOBSERVER_H
#define IOBSERVER_H

class IObserver {
public:
    virtual ~IObserver() {}
    virtual void UpdateObserver() = 0;
};

#endif //IOBSERVER_H
