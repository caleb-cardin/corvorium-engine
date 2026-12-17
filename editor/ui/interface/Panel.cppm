// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module UI:Panel;

namespace Corvorium::UI {
export class Panel {
protected:
    Panel() = default;
public:
    virtual ~Panel() = default;

    Panel(const Panel&) = default;
    Panel& operator=(const Panel&) = default;

    Panel(Panel&&) = default;
    Panel& operator=(Panel&&) = default;

    virtual bool Draw() = 0;

private:

};

}

