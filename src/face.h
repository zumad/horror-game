// What letters look like. Apart from the drawing of them, so that a place can say how something in it is written.
#pragma once

enum class Face {
    Type, Serif, Italic,                                     // printed
    Hand,                                                    // Walt's own, and after it everybody else's:
    Pask, Lorraine, Jim, Dot, Clerk,                         // whoever writes in 1957
    Edith, Keeper, Peg, Sister, Teacher, Child, Joss, Smith, Driver,  // and in Harken, before the water
    Count
};
