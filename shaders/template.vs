#version 330 core

layout(location=0) in vec3 norm;
layout(location=1) in vec3 pos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 trs;
uniform float morph;
uniform vec3 sphere_scale;
uniform float sphere_inflation;

out vec3 frag_norm;
out vec3 frag_pos;

void main() {
        vec3 model_pos = vec3(trs * vec4(pos, 1.0));
        vec3 model_norm = normalize(mat3(transpose(inverse(trs))) * norm);
        vec3 sphere_basis = model_pos * sphere_scale + model_norm * sphere_inflation;
        float basis_length = length(sphere_basis);
        vec3 sphere_direction = basis_length > 0.0 ? sphere_basis / basis_length : vec3(0.0, 1.0, 0.0);
        vec3 sphere_pos = sphere_direction * 0.5;
        vec3 morphed_pos = mix(model_pos, sphere_pos, morph);
        vec3 sphere_norm = basis_length > 0.0 ? sphere_direction : model_norm;
        vec3 morphed_norm = normalize(mix(model_norm, sphere_norm, morph));
        vec4 world_pos = model * vec4(morphed_pos, 1.0);

        frag_pos = world_pos.xyz;
        frag_norm = mat3(transpose(inverse(model))) * morphed_norm;
        gl_Position = projection * view * world_pos;
}
