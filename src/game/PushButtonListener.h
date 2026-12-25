#pragma once

#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "toshi/kernel/TEvent.h"

namespace jpog
{

// Listens to a PGUIPushButton, whose emitter is that of its base PGUIButton. Callbacks that take a PGUIPushButton need
// a cast, which the original has too.
template <class Receiver> using PushButtonListener = Toshi::TListener<Receiver, PGUIPushButton, Toshi::TGUIActionEvent>;

template <class Receiver>
void ListenToPushButton(PushButtonListener<Receiver>& listener, const PGUIDialog& dialog, const char* button,
                        Receiver* receiver, typename PushButtonListener<Receiver>::TypedCallback callback)
{
	Toshi::TGenericEmitter* emitter = static_cast<PGUIButton*>(dialog.FindNamedChild(button))->GetActionEmitter();
	listener.Connect(static_cast<Toshi::TEmitter<PGUIPushButton, Toshi::TGUIActionEvent>*>(emitter), receiver, callback,
	                 0);
}

} // namespace jpog
