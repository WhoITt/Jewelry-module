#pragma once

// Команды библиотеки профилей:
//   RINGSWEEP     — кольцо по профилю из библиотеки (встроенные revolve / sweep nanoCAD);
//   PROFILEEDIT   — открыть контур записи библиотеки в чертеже для правки;
//   PROFILESAVE   — сохранить контур: новой редакцией открытой записи (тот же id),
//                   копией или новым профилем;
//   PROFILELIST   — показать профили библиотеки;
//   PROFILEINSERT — вставить профиль в чертёж как заготовку для нового профиля;

namespace vkr {
	namespace commands {

		void registerProfileCommands();
		void unregisterProfileCommands();

	} // namespace commands
} // namespace vkr
