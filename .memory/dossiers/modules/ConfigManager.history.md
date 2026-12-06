# modules/ConfigManager (History)

## Invariants & contracts

### [docseed-30aee9e4] **Single Responsibility Principle (SRP)**: Every class, module, or function should have one, and only one, reason to change.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-350addae] *Recommendation*: Move `globalStateMode` into `ConfigManager` and inject it where needed.
`invariant · kind: semantic · anchors: modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-4384cb27] **Use Interfaces (`i`-prefixed abstract classes)**: Define contracts for behaviors. This decouples the consumer from the concrete implementation.
`contract · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-4b995d99] **Law of Demeter (Principle of Least Knowledge)**: A component should only talk to its immediate friends and avoid reaching through multiple objects.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-4c4c5e13] **Minimize Global State**: Avoid global variables (`extern` or globally scoped instances) whenever possible. Global state makes testing difficult and obscures dependencies. Use Dependency Injection (DI) or Singleton patterns selectively instead of floating global objects.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-4ef3ff97] **Dependency Injection**: Pass dependencies into constructors or `begin()` methods rather than having components instantiate their own dependencies.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-6ba95ac0] **Immutable State**: If an object does not need to change state after creation, initialize it via the constructor and do not expose setters.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-79e4ee14] **Dependency Inversion Principle (DIP)**: High-level modules should not depend on low-level modules. Both should depend on abstractions (e.g., interfaces). Abstractions should not depend on details. Details should depend on abstractions.
`contract · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-853d88fa] **Clear Interfaces**: Public methods should define *what* the object does, not *how* it does it.
`contract · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-88ec11c8] **Data Hiding**: All member variables should be `private` or `protected`. State changes should only occur through clearly defined public methods.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-89caba26] *Recommendation*: Extract networking logic into a new `NetworkManager` class.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-9209944c] *Issue*: `int globalStateMode` is exposed globally.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-d67976dd] **Open/Closed Principle (OCP)**: Software entities should be open for extension but closed for modification. Use interfaces and polymorphism to allow new features without changing existing code.
`contract · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-ec55056a] **Decouple Hardware from Logic**: Separate hardware-specific calls from business logic.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-fe0122d8] *Issue*: `moduleX.cpp` handles both networking and display logic.
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

## Procedures / Recipes

### [docseed-17600b4c] **Abstraction & Interfaces**: What interfaces need to be created?
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-2a4f524d] **Modular Structure & Responsibilities**: What should be extracted?
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-3c5d29c1] Missing interfaces for swappable components.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-5616217d] Ensure the code remains compilable after each logical step. If you remove global variables, ensure they are properly passed into the dependent objects.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-585b27ed] Update the bootstrapping code to use Dependency Injection.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-5e07c6bc] Overcrowded files or classes violating SRP.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-6321136f] Disorganized global state or excessive `extern` variables.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-718c2658] Step 2 — Add the Framework as a Submodule: `git submodule add https://github.com/matthewmcneill/esp32-app-foundation.git framework`
`recipe · kind: procedural · anchors: include/interfaces/ITickable.hpp, include/interfaces/IConfigurable.hpp, modules/ConfigManager/ConfigManager.hpp, include/interfaces/IWebContributor.hpp · source_doc: .agents/skills/framework-setup/SKILL.md · evidence: doc:.agents/skills/framework-setup/SKILL.md`

### [docseed-86983b76] Direct instantiation of complex dependencies instead of DI.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-9ab44779] **Encapsulation & Global State**: Which globals can be grouped or injected?
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`

### [docseed-9cf52f18] Shift global state into localized configurations or manager classes.
`recipe · kind: procedural · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp, modules/ConfigManager/ConfigManager.hpp · source_doc: .agents/skills/oo-expert/SKILL.md · evidence: doc:.agents/skills/oo-expert/SKILL.md`
