#pragma once

#include "components.h"
#include "world.h"
#include "mode.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

namespace ECS
{
    namespace Systems
    {
        // Basic movement example: velocity is expressed in world units/second,
        // so multiplying by deltaTime keeps motion consistent at different FPS.
        inline void movement(Registry &registry, float deltaTime)
        {
            for (Entity entity : registry.view<Transform, Velocity>())
            {
                Transform &transform = registry.get<Transform>(entity);
                const Velocity &velocity = registry.get<Velocity>(entity);
                transform.position += velocity.unitsPerSecond * deltaTime;
            }
        }

        // Moves entities explicitly given PlayerMovement and KeyboardInput.
        // The preview attaches these components to the object named "player".
        inline void player_movement(Registry &registry, float deltaTime, Modes::Mode mode)
        {
            if (deltaTime <= 0.0f)
                return;
            for (Entity entity : registry.view<Transform, RigidBody, KeyboardInput, PlayerMovement>())
            {
                const KeyboardInput &input = registry.get<KeyboardInput>(entity);
                const PlayerMovement &control = registry.get<PlayerMovement>(entity);
                const float axis = (input.is_down(control.rightKey) ? 1.0f : 0.0f) -
                                   (input.is_down(control.leftKey) ? 1.0f : 0.0f);
                RigidBody &body = registry.get<RigidBody>(entity);
                body.velocity.x = axis * control.speed;
                registry.get<Transform>(entity).position.x += body.velocity.x * deltaTime;
                if (mode == Modes::Mode::Maker2D && std::abs(axis) > 0.0f)
                {
                    if (SceneObjectLink *link = registry.try_get<SceneObjectLink>(entity);
                        link != nullptr && link->object != nullptr)
                        link->object->flipped = axis < 0.0f;
                }

                // Space jumps only for gravity-enabled players after collision
                // resolution has marked them as standing on a solid surface.
                if (input.was_pressed(control.jumpKey) && registry.has<Gravity>(entity))
                {
                    Grounded *grounded = registry.try_get<Grounded>(entity);
                    if (grounded != nullptr && grounded->value)
                    {
                        body.velocity.y = mode == Modes::Mode::Maker2D
                                              ? -std::abs(control.jumpSpeed2D)
                                              : std::abs(control.jumpSpeed3D);
                        grounded->value = false;
                    }
                }
            }
        }

        // Advances the selected named sprite clip and mirrors its time/state
        // to the scene object for rendering. Non-looping clips stop on their
        // final frame and expose finished=true for gameplay transitions.
        inline void animation(Registry &registry, float deltaTime)
        {
            for (Entity entity : registry.view<AnimationController, SceneObjectLink>())
            {
                AnimationController &controller = registry.get<AnimationController>(entity);
                GameObject *object = registry.get<SceneObjectLink>(entity).object;
                if (object == nullptr || object->animationClips.empty())
                    continue;

                const auto findClip = [&](const std::string &name)
                {
                    return std::find_if(object->animationClips.begin(), object->animationClips.end(),
                                        [&](const SpriteAnimationClip &clip) { return clip.name == name; });
                };
                if (controller.changeRequested)
                    controller.changeRequested = false;
                else if (!object->currentAnimation.empty() &&
                         object->currentAnimation != controller.currentClip)
                    controller.play(object->currentAnimation);
                if (controller.currentClip.empty())
                    controller.currentClip = object->animationClips.front().name;

                auto clip = findClip(controller.currentClip);
                if (clip == object->animationClips.end())
                {
                    controller.currentClip = object->animationClips.front().name;
                    clip = object->animationClips.begin();
                    controller.elapsed = 0.0f;
                    controller.finished = false;
                    controller.playing = true;
                }

                const int frameCount = std::max(1, clip->frameRects.empty()
                                                        ? clip->frameCount
                                                        : static_cast<int>(clip->frameRects.size()));
                const float fps = std::max(0.01f, clip->fps);
                const float duration = static_cast<float>(frameCount) / fps;
                if (controller.playing && deltaTime > 0.0f)
                {
                    controller.elapsed += deltaTime;
                    // Attacks are always one-shots. Holding the attack input
                    // requests another play after this pass reaches its end.
                    if (clip->loop && controller.currentClip != "attack")
                    {
                        controller.elapsed = std::fmod(controller.elapsed, duration);
                    }
                    else if (controller.elapsed >= duration)
                    {
                        controller.elapsed = static_cast<float>(frameCount - 1) / fps;
                        controller.playing = false;
                        controller.finished = true;
                    }
                }

                object->currentAnimation = controller.currentClip;
                object->animationElapsed = controller.elapsed;
                object->spriteAnimated = true;
            }
        }

        // Applies queued hit/damage requests, then removes the one-frame request
        // entity. Make a new request entity for each hit so multiple attacks can
        // land on one target during the same frame.
        inline void combat(Registry &registry, float)
        {
            for (Entity requestEntity : registry.view<DamageRequest>())
            {
                const DamageRequest request = registry.get<DamageRequest>(requestEntity);
                if (Health *health = registry.try_get<Health>(request.target))
                {
                    health->current = std::max(0.0f, health->current - std::max(0.0f, request.amount));
                    health->dead = health->current <= 0.0f;
                }
                registry.destroy(requestEntity);
            }
        }

        // Keeps health data valid even if another system or a script changed it.
        inline void health(Registry &registry, float)
        {
            for (Entity entity : registry.view<Health>())
            {
                Health &value = registry.get<Health>(entity);
                value.maximum = std::max(0.0f, value.maximum);
                value.current = std::clamp(value.current, 0.0f, value.maximum);
                value.dead = value.current <= 0.0f;
            }
        }

        // Example level-up curve: each level raises the next XP requirement by
        // thresholdMultiplier. Put rewards/unlocks in a separate system later.
        inline void progression(Registry &registry, float)
        {
            for (Entity entity : registry.view<Experience>())
            {
                Experience &xp = registry.get<Experience>(entity);
                xp.level = std::max(1, xp.level);
                xp.nextLevel = std::max(1.0f, xp.nextLevel);
                xp.thresholdMultiplier = std::max(1.0f, xp.thresholdMultiplier);
                while (xp.current >= xp.nextLevel)
                {
                    xp.current -= xp.nextLevel;
                    ++xp.level;
                    xp.nextLevel = std::ceil(xp.nextLevel * xp.thresholdMultiplier);
                }
            }
        }

        struct Bounds
        {
            glm::vec3 min;
            glm::vec3 max;
        };

        inline Bounds bounds(const Transform &transform, const Collider &collider, bool is2D)
        {
            glm::vec3 center = transform.position + glm::vec3(collider.hitbox);
            if (is2D)
                center = transform.position + transform.scale * 0.5f +
                         glm::vec3(collider.hitbox.x, collider.hitbox.y, 0.0f);
            const glm::vec3 halfExtent = glm::abs(transform.scale) * std::abs(collider.hitbox.w);
            return {center - halfExtent, center + halfExtent};
        }

        inline bool overlaps_x(const Bounds &a, const Bounds &b)
        {
            return a.max.x > b.min.x && a.min.x < b.max.x;
        }

        inline bool overlaps_xz(const Bounds &a, const Bounds &b)
        {
            return overlaps_x(a, b) && a.max.z > b.min.z && a.min.z < b.max.z;
        }

        // A single attack clip can damage one nearby damageable object once.
        // The target's Health is authored by setting Health above zero in the
        // editor; range is a short box in front of the player's facing side.
        inline void player_attack(Registry &registry, Modes::Mode mode)
        {
            const auto isPlayerName = [](const std::string &name)
            {
                std::string normalized = name;
                std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                               [](unsigned char character)
                               { return static_cast<char>(std::tolower(character)); });
                return normalized == "player";
            };
            for (Entity player : registry.view<Transform, Collider, SceneObjectLink,
                                                AnimationController, AttackState>())
            {
                GameObject *playerObject = registry.get<SceneObjectLink>(player).object;
                AnimationController &animation = registry.get<AnimationController>(player);
                if (playerObject == nullptr || !isPlayerName(playerObject->name) ||
                    animation.currentClip != "attack" || animation.playSerial == 0)
                    continue;

                AttackState &attack = registry.get<AttackState>(player);
                if (attack.lastHitPlaySerial == animation.playSerial)
                    continue;

                const bool is2D = mode == Modes::Mode::Maker2D;
                if (!registry.get<Collider>(player).enabled)
                    continue;
                const Bounds playerBounds = bounds(registry.get<Transform>(player),
                                                   registry.get<Collider>(player), is2D);

                Entity hitTarget = InvalidEntity;
                float nearestDistance = std::numeric_limits<float>::max();
                for (Entity target : registry.view<Transform, Collider, SceneObjectLink, Health>())
                {
                    if (target == player)
                        continue;
                    GameObject *targetObject = registry.get<SceneObjectLink>(target).object;
                    Health &health = registry.get<Health>(target);
                    if (targetObject == nullptr || isPlayerName(targetObject->name) || health.dead ||
                        !registry.get<Collider>(target).enabled)
                        continue;

                    const Bounds targetBounds = bounds(registry.get<Transform>(target),
                                                       registry.get<Collider>(target), is2D);
                    const bool overlap = is2D
                        ? overlaps_x(playerBounds, targetBounds) &&
                              playerBounds.max.y > targetBounds.min.y && playerBounds.min.y < targetBounds.max.y
                        : overlaps_xz(playerBounds, targetBounds) &&
                              playerBounds.max.y > targetBounds.min.y && playerBounds.min.y < targetBounds.max.y;
                    if (!overlap)
                        continue;

                    const float distance = std::abs((targetBounds.min.x + targetBounds.max.x) * 0.5f -
                                                    (playerBounds.min.x + playerBounds.max.x) * 0.5f);
                    if (distance < nearestDistance)
                    {
                        nearestDistance = distance;
                        hitTarget = target;
                    }
                }

                if (hitTarget == InvalidEntity)
                    continue;
                attack.lastHitPlaySerial = animation.playSerial;
                Health &health = registry.get<Health>(hitTarget);
                health.current = std::max(0.0f, health.current - 1.0f);
                health.dead = health.current <= 0.0f;
                GameObject *targetObject = registry.get<SceneObjectLink>(hitTarget).object;
                if (targetObject != nullptr)
                {
                    targetObject->health = health.current;
                    targetObject->flashAmount = health.dead ? 0.0f : 1.0f;
                    targetObject->runtimeHidden = health.dead;
                }
                const HealthVFX *healthVfx = registry.try_get<HealthVFX>(hitTarget);
                const Bounds targetBounds = bounds(registry.get<Transform>(hitTarget),
                                                   registry.get<Collider>(hitTarget), is2D);
                const glm::vec3 effectPosition = (targetBounds.min + targetBounds.max) * 0.5f;
                const glm::vec3 effectScale = targetObject == nullptr
                                                  ? glm::vec3(1.0f)
                                                  : glm::abs(targetObject->_scale);
                auto queueVfx = [&](const std::string &preset)
                {
                    if (preset.empty())
                        return;
                    const Entity event = registry.create();
                    registry.emplace<VFXEvent>(event, VFXEvent{preset, effectPosition, effectScale});
                };
                if (healthVfx != nullptr)
                    queueVfx(healthVfx->onHit);
                if (health.dead && healthVfx != nullptr)
                    queueVfx(healthVfx->onDeath);
                HitFlash *flash = registry.try_get<HitFlash>(hitTarget);
                if (flash == nullptr)
                    flash = &registry.emplace<HitFlash>(hitTarget);
                flash->remaining = health.dead ? 0.0f : flash->duration;
            }
        }

        inline void hit_flash(Registry &registry, float deltaTime)
        {
            for (Entity entity : registry.view<SceneObjectLink, HitFlash>())
            {
                HitFlash &flash = registry.get<HitFlash>(entity);
                flash.remaining = std::max(0.0f, flash.remaining - deltaTime);
                if (GameObject *object = registry.get<SceneObjectLink>(entity).object)
                    object->flashAmount = flash.remaining > 0.0f ? 1.0f : 0.0f;
            }
        }

        inline void enemy_attack_emitters(Registry &registry, float deltaTime, Modes::Mode mode)
        {
            Entity player = InvalidEntity;
            for (Entity entity : registry.view<Transform, SceneObjectLink>())
            {
                GameObject *object = registry.get<SceneObjectLink>(entity).object;
                if (object == nullptr)
                    continue;
                std::string name = object->name;
                std::transform(name.begin(), name.end(), name.begin(),
                               [](unsigned char character)
                               { return static_cast<char>(std::tolower(character)); });
                if (name == "player")
                {
                    player = entity;
                    break;
                }
            }
            if (player == InvalidEntity)
                return;

            const bool is2D = mode == Modes::Mode::Maker2D;
            for (Entity owner : registry.view<Transform, SceneObjectLink, AttackEmitter>())
            {
                GameObject *ownerObject = registry.get<SceneObjectLink>(owner).object;
                if (ownerObject == nullptr || ownerObject->runtimeHidden)
                    continue;
                std::string ownerName = ownerObject->name;
                std::transform(ownerName.begin(), ownerName.end(), ownerName.begin(),
                               [](unsigned char character)
                               { return static_cast<char>(std::tolower(character)); });
                if (ownerName == "player")
                    continue;

                if (const Health *health = registry.try_get<Health>(owner);
                    health != nullptr && (health->dead || health->current <= 0.0f))
                    continue;

                AttackEmitter &emitter = registry.get<AttackEmitter>(owner);
                if (emitter.attacks.empty())
                    continue;
                emitter.cooldownRemaining -= deltaTime;
                if (emitter.cooldownRemaining > 0.0f)
                    continue;

                const Attacks::Definition &attack = emitter.attacks[emitter.nextAttack % emitter.attacks.size()];
                emitter.nextAttack = (emitter.nextAttack + 1) % emitter.attacks.size();
                emitter.cooldownRemaining = std::max(0.05f, attack.cooldown);
                const Transform &ownerTransform = registry.get<Transform>(owner);
                const Transform &playerTransform = registry.get<Transform>(player);
                glm::vec3 origin = ownerTransform.position;
                glm::mat4 ownerRotation(1.0f);
                ownerRotation = glm::rotate(ownerRotation, ownerTransform.rotation.x, glm::vec3(1.0f, 0.0f, 0.0f));
                ownerRotation = glm::rotate(ownerRotation, ownerTransform.rotation.y, glm::vec3(0.0f, 1.0f, 0.0f));
                ownerRotation = glm::rotate(ownerRotation, ownerTransform.rotation.z, glm::vec3(0.0f, 0.0f, 1.0f));
                const glm::vec3 localSpawnOffset = ownerRotation * glm::vec4(attack.spawnOffset, 0.0f);
                glm::vec3 target = playerTransform.position;
                if (is2D)
                {
                    origin += glm::vec3(ownerTransform.scale.x * 0.5f, ownerTransform.scale.y * 0.5f, 0.0f);
                    target += glm::vec3(playerTransform.scale.x * 0.5f, playerTransform.scale.y * 0.5f, 0.0f);
                }
                origin += localSpawnOffset;
                glm::vec3 baseDirection = target - origin;
                if (glm::length(baseDirection) < 0.0001f)
                    baseDirection = glm::vec3(1.0f, 0.0f, 0.0f);
                else
                    baseDirection = glm::normalize(baseDirection);

                for (int index = 0; index < attack.projectileCount; ++index)
                {
                    const float t = attack.projectileCount == 1
                                        ? 0.5f
                                        : static_cast<float>(index) / static_cast<float>(attack.projectileCount - 1);
                    const float angle = glm::radians((t - 0.5f) * attack.spreadDegrees);
                    const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), angle,
                                                           glm::vec3(0.0f, 0.0f, 1.0f));
                    const glm::vec3 direction = glm::normalize(glm::vec3(rotation * glm::vec4(baseDirection, 0.0f)));
                    const float size = std::max(1.0f, attack.projectileSize);
                    const Entity projectile = registry.create();
                    Transform projectileTransform;
                    projectileTransform.scale = is2D ? glm::vec3(size, size, 0.0f)
                                                     : glm::vec3(size * 0.02f);
                    projectileTransform.position = is2D
                        ? origin - glm::vec3(size * 0.5f, size * 0.5f, 0.0f)
                        : origin;
                    registry.emplace<Transform>(projectile, projectileTransform);
                    registry.emplace<RigidBody>(projectile,
                        RigidBody{direction * attack.projectileSpeed, false});
                    registry.emplace<Collider>(projectile,
                        Collider{glm::vec4(0.0f, 0.0f, 0.0f, attack.hitboxScale), true});
                    registry.emplace<Projectile>(projectile,
                        Projectile{owner, attack.damage, attack.lifetime, attack.hitboxScale,
                                   size, attack.tint, attack.spriteAssetId, attack.impactVfx});
                }
            }
        }

        inline void projectile_motion_and_collision(Registry &registry, float deltaTime, Modes::Mode mode)
        {
            const bool is2D = mode == Modes::Mode::Maker2D;
            std::vector<Entity> remove;
            const auto players = registry.view<Transform, Collider, SceneObjectLink, Health>();
            for (Entity projectileEntity : registry.view<Transform, RigidBody, Collider, Projectile>())
            {
                Transform &transform = registry.get<Transform>(projectileEntity);
                RigidBody &body = registry.get<RigidBody>(projectileEntity);
                Projectile &projectile = registry.get<Projectile>(projectileEntity);
                projectile.lifetime -= deltaTime;
                transform.position += body.velocity * deltaTime;
                if (projectile.lifetime <= 0.0f)
                {
                    remove.push_back(projectileEntity);
                    continue;
                }

                const Bounds projectileBounds = bounds(transform, registry.get<Collider>(projectileEntity), is2D);
                for (Entity player : players)
                {
                    GameObject *playerObject = registry.get<SceneObjectLink>(player).object;
                    const Health &playerHealth = registry.get<Health>(player);
                    if (player == projectile.owner || playerObject == nullptr || playerObject->runtimeHidden ||
                        playerHealth.dead || !registry.get<Collider>(player).enabled)
                        continue;
                    std::string playerName = playerObject->name;
                    std::transform(playerName.begin(), playerName.end(), playerName.begin(),
                                   [](unsigned char character)
                                   { return static_cast<char>(std::tolower(character)); });
                    if (playerName != "player")
                        continue;

                    const Bounds playerBounds = bounds(registry.get<Transform>(player),
                                                       registry.get<Collider>(player), is2D);
                    const bool overlap = is2D
                        ? overlaps_x(projectileBounds, playerBounds) &&
                              projectileBounds.max.y > playerBounds.min.y && projectileBounds.min.y < playerBounds.max.y
                        : overlaps_xz(projectileBounds, playerBounds) &&
                              projectileBounds.max.y > playerBounds.min.y && projectileBounds.min.y < playerBounds.max.y;
                    if (!overlap)
                        continue;

                    Health &health = registry.get<Health>(player);
                    health.current = std::max(0.0f, health.current - std::max(0.0f, projectile.damage));
                    health.dead = health.current <= 0.0f;
                    playerObject->health = health.current;
                    playerObject->flashAmount = 1.0f;
                    if (HealthVFX *healthVfx = registry.try_get<HealthVFX>(player);
                        healthVfx != nullptr && !healthVfx->onHit.empty())
                    {
                        const Entity event = registry.create();
                        registry.emplace<VFXEvent>(event,
                            VFXEvent{healthVfx->onHit, playerObject->_position + playerObject->_scale * 0.5f,
                                     glm::abs(playerObject->_scale)});
                    }
                    if (health.dead)
                    {
                        if (HealthVFX *healthVfx = registry.try_get<HealthVFX>(player);
                            healthVfx != nullptr && !healthVfx->onDeath.empty())
                        {
                            const Entity event = registry.create();
                            registry.emplace<VFXEvent>(event,
                                VFXEvent{healthVfx->onDeath,
                                         playerObject->_position + playerObject->_scale * 0.5f,
                                         glm::abs(playerObject->_scale)});
                        }
                    }
                    if (!projectile.impactVfx.empty())
                    {
                        const Entity event = registry.create();
                        registry.emplace<VFXEvent>(event,
                            VFXEvent{projectile.impactVfx, playerObject->_position + playerObject->_scale * 0.5f,
                                     glm::abs(playerObject->_scale)});
                    }
                    HitFlash *flash = registry.try_get<HitFlash>(player);
                    if (flash == nullptr)
                        flash = &registry.emplace<HitFlash>(player);
                    flash->remaining = flash->duration;
                    remove.push_back(projectileEntity);
                    break;
                }
            }
            for (Entity entity : remove)
                registry.destroy(entity);
        }

        // Integrates gravity for bodies that opted in. The sign and strength
        // follow the current maker conventions (2D screen Y points downward).
        inline void gravity(Registry &registry, float deltaTime, Modes::Mode mode)
        {
            const float acceleration = mode == Modes::Mode::Maker2D ? 980.0f : -9.81f;
            for (Entity entity : registry.view<Transform, RigidBody, Gravity, PreviousPosition>())
            {
                if (!registry.get<Gravity>(entity).enabled)
                    continue;
                Transform &transform = registry.get<Transform>(entity);
                RigidBody &body = registry.get<RigidBody>(entity);
                registry.get<PreviousPosition>(entity).value = transform.position;
                body.velocity.y += acceleration * deltaTime;
                transform.position.y += body.velocity.y * deltaTime;
            }
        }

        // Starter collision response: resolve vertical platform/floor contact
        // for gravity bodies. This is intentionally small and can be replaced
        // with a broader AABB, tile-map, or physics-engine system later.
        inline void collision(Registry &registry, Modes::Mode mode)
        {
            const bool is2D = mode == Modes::Mode::Maker2D;
            for (Entity falling : registry.view<Transform, RigidBody, Gravity, Collider, PreviousPosition>())
            {
                const Gravity &gravityComponent = registry.get<Gravity>(falling);
                RigidBody &body = registry.get<RigidBody>(falling);
                // A body can be both gravity-driven and solid. `solid` only
                // controls whether this entity blocks other falling bodies;
                // it must not disable its own collision response.
                if (!gravityComponent.enabled || !registry.get<Collider>(falling).enabled)
                    continue;

                Grounded *grounded = registry.try_get<Grounded>(falling);
                if (grounded != nullptr)
                    grounded->value = false;

                Transform &transform = registry.get<Transform>(falling);
                const glm::vec3 previousPosition = registry.get<PreviousPosition>(falling).value;
                Transform previousTransform = transform;
                previousTransform.position = previousPosition;
                const Bounds previous = bounds(previousTransform, registry.get<Collider>(falling), is2D);
                const Bounds current = bounds(transform, registry.get<Collider>(falling), is2D);
                float contactY = is2D ? std::numeric_limits<float>::max()
                                      : -std::numeric_limits<float>::max();

                for (Entity other : registry.view<Transform, RigidBody, Collider>())
                {
                    if (other == falling)
                        continue;
                    const RigidBody &otherBody = registry.get<RigidBody>(other);
                    const Collider &otherCollider = registry.get<Collider>(other);
                    if (!otherBody.solid || !otherCollider.enabled)
                        continue;

                    const Bounds platform = bounds(registry.get<Transform>(other), otherCollider, is2D);
                    if (is2D)
                    {
                        const bool crossedTop = previous.max.y <= platform.min.y + 0.5f &&
                                                current.max.y >= platform.min.y;
                        if (overlaps_x(current, platform) && body.velocity.y >= 0.0f && crossedTop)
                            contactY = std::min(contactY, platform.min.y);
                    }
                    else
                    {
                        const bool crossedBottom = previous.min.y >= platform.max.y - 0.01f &&
                                                   current.min.y <= platform.max.y;
                        if (overlaps_xz(current, platform) && body.velocity.y <= 0.0f && crossedBottom)
                            contactY = std::max(contactY, platform.max.y);
                    }
                }

                if (is2D && contactY < std::numeric_limits<float>::max())
                {
                    transform.position.y += contactY - current.max.y;
                    body.velocity.y = 0.0f;
                    if (grounded != nullptr)
                        grounded->value = true;
                }
                else if (!is2D && contactY > -std::numeric_limits<float>::max())
                {
                    transform.position.y += contactY - current.min.y;
                    body.velocity.y = 0.0f;
                    if (grounded != nullptr)
                        grounded->value = true;
                }
            }
        }
    }

    // Call once when creating a World. The order here is intentional: apply
    // combat requests first, then normalize health, then process XP progression.
    inline void install_core_systems(World &world)
    {
        world.add_system(Systems::movement);
        world.add_system(Systems::combat);
        world.add_system(Systems::health);
        world.add_system(Systems::progression);
    }

    inline void install_physics_systems(World &world, Modes::Mode mode)
    {
        world.add_system([mode](Registry &registry, float deltaTime)
                         { Systems::gravity(registry, deltaTime, mode); });
        world.add_system([mode](Registry &registry, float)
                         { Systems::collision(registry, mode); });
    }
}
