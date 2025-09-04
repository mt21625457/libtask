# CLAUDE.md

> Think carefully and implement the most concise solution that changes as little code as possible.

## CODEBASE: LIBTASK - C++ Task Scheduling Framework

### Development Guidelines

**IMPORTANT**: 这是一个**头文件工程**，我们在 `include/co_task/` 目录下开发新功能，**不要修改** `include/task/` 下的原有代码。

- **Header-Only Library**: 所有实现都在头文件中，无需编译链接
- **New Development Path**: `include/co_task/` - 所有新的co_task框架代码
- **Legacy Code Protection**: `include/task/` - 原有代码，保持不变
- **Namespace Separation**: 使用 `co_task::` 命名空间，与原有 `task::` 命名空间分离

### Project-Specific Instructions

- 所有新功能在 co_task 命名空间下实现
- 保持与原有 task 框架的兼容性
- 新的错误处理机制使用 expected<T,E> 而非异常
- 遵循现有的 C++20 协程模式

### Testing

Always run tests before committing:
- Build and test the co_task framework
- Ensure no regression in original task framework

### Code Style

Follow existing patterns in the codebase:
- Use snake_case naming convention
- **Header-only implementation**: 所有代码实现在 .hpp 文件中
- RAII resource management
- Template-heavy design for flexibility
- Inline functions for performance optimization
