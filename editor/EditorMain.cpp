// Copyright © 2026 Caleb Cardin. All rights reserved.
import CorvoriumEngine;
import Editor;

using namespace Corvorium;

int main(int argc, const char** argv)
{
    auto engine = Engine::CreateInstance();
    Editor::EditorClient client{*engine.get()};

    const i32 retVal = client.Run();
    return retVal;
}
