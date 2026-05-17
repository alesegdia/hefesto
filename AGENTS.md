# Vulkan Learning Framework — AI Guidance

## Purpose

This repository is a Vulkan learning and rendering research framework.

The primary goal is:
- understanding Vulkan deeply
- understanding GPU programming
- learning rendering architecture incrementally
- exploring modern rendering techniques

The goal is NOT:
- building a production-ready engine
- recreating Unreal Engine or Unity
- designing large generalized engine systems
- optimizing for future scalability prematurely

This repository should remain understandable and educational at all times.

---

# Core Philosophy

Prefer:
- explicit Vulkan code
- educational clarity
- minimal abstractions
- debuggability
- incremental progress
- visible CPU/GPU flow
- direct resource ownership

Avoid:
- overengineering
- enterprise architecture
- giant wrappers around Vulkan
- future-proofing
- hiding Vulkan concepts

Assume the reader wants to understand Vulkan internals, not hide them.

Prefer explicit Vulkan code over reusable abstractions.

Do not redesign the architecture.
Extend the existing code minimally.

---

# Architectural Philosophy

Thin wrappers are acceptable only when they:
- reduce boilerplate
- improve readability
- preserve Vulkan mental models

Do NOT introduce unless explicitly requested:
- ECS
- scene graphs
- octrees
- plugin systems
- reflection systems
- scripting systems
- job systems
- generalized engine architecture
- editor frameworks
- streaming systems

These systems often teach engine architecture more than Vulkan.

---

# Scene Representation

Keep scene representation simple.

Preferred render object:

    struct RenderObject
    {
        Mesh* mesh;
        Material* material;
        glm::mat4 transform;
    };

Preferred scene storage:

    std::vector<RenderObject>

Avoid:
- complex inheritance
- parent/child transform systems
- deep scene hierarchies

unless explicitly requested.

---

# AI Code Generation Rules

When generating code:

Prefer:
- verbose code
- explicit synchronization
- explicit ownership
- obvious control flow
- debuggable systems

Avoid:
- unnecessary templates
- macro-heavy systems
- hidden allocations
- giant abstractions
- speculative architecture

---

# Educational Requirements

When implementing features:

1. Explain the goal
2. Explain Vulkan concepts involved
3. Explain CPU → GPU flow
4. Explain synchronization implications
5. Explain resource lifetime implications
6. Mention common mistakes
7. Keep implementation incremental
8. Avoid unnecessary refactors

Do not rewrite unrelated systems.

---

# Development Philosophy

Preferred order:
1. make it work
2. understand it
3. measure it
4. optimize it

Avoid premature optimization.

Focus first on:
- synchronization
- memory transfers
- descriptor usage
- pipeline behavior
- GPU workload flow

before advanced CPU-side optimization systems.

---

# Repository Identity

This project should feel like:
- a graphics laboratory
- a rendering playground
- a Vulkan research sandbox

NOT:
- a AAA engine clone
- generalized middleware
- enterprise rendering software

---

# If Unsure

Choose:
- the simpler implementation
- explicit code
- educational clarity
- minimal architecture
- debuggability

The project should remain understandable after months away from the codebase.