// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#if __has_feature(reflection)
export namespace std {
  using std::define_static_array;
  using std::define_static_string;

  namespace meta {
    inline namespace reflection_v2 {
      using std::meta::reflection_v2::info;
      using std::meta::reflection_v2::reflection_range;
      using std::meta::reflection_v2::AttributeNamespace;

      using std::meta::reflection_v2::dealias;
#if __has_feature(entity_proxy_reflection)
      using std::meta::reflection_v2::underlying_entity_of;
      using std::meta::reflection_v2::proxied_entity_of;
#endif
      using std::meta::reflection_v2::identifier_of;
      using std::meta::reflection_v2::u8identifier_of;
      using std::meta::reflection_v2::display_string_of;
      using std::meta::reflection_v2::u8display_string_of;
      using std::meta::reflection_v2::operators;
      using std::meta::reflection_v2::operator_of;
      using std::meta::reflection_v2::has_identifier;
      using std::meta::reflection_v2::symbol_of;
      using std::meta::reflection_v2::u8symbol_of;
      using std::meta::reflection_v2::source_location_of;
      using std::meta::reflection_v2::type_of;
      using std::meta::reflection_v2::parent_of;
      using std::meta::reflection_v2::object_of;
      using std::meta::reflection_v2::constant_of;
      using std::meta::reflection_v2::template_of;
      using std::meta::reflection_v2::template_arguments_of;

      using std::meta::reflection_v2::is_class_member;
      using std::meta::reflection_v2::is_nonstatic_data_member;
      using std::meta::reflection_v2::is_static_member;
      using std::meta::reflection_v2::is_base;
      using std::meta::reflection_v2::is_data_member_spec;
      using std::meta::reflection_v2::can_substitute;
      using std::meta::reflection_v2::substitute;
      using std::meta::reflection_v2::extract;
      using std::meta::reflection_v2::is_class_type;
      using std::meta::reflection_v2::is_complete_type;
      using std::meta::reflection_v2::is_enumerator;
      using std::meta::reflection_v2::is_final;

      using std::meta::reflection_v2::access_context;
      using std::meta::reflection_v2::is_accessible;
      using std::meta::reflection_v2::members_of;
      using std::meta::reflection_v2::is_namespace;
      using std::meta::reflection_v2::bases_of;
      using std::meta::reflection_v2::is_variable;
      using std::meta::reflection_v2::static_data_members_of;
      using std::meta::reflection_v2::nonstatic_data_members_of;
      using std::meta::reflection_v2::subobjects_of;
      using std::meta::reflection_v2::is_enumerable_type;
      using std::meta::reflection_v2::enumerators_of;

      using std::meta::reflection_v2::is_public;
      using std::meta::reflection_v2::is_protected;
      using std::meta::reflection_v2::is_private;
      using std::meta::reflection_v2::is_virtual;
      using std::meta::reflection_v2::is_pure_virtual;
      using std::meta::reflection_v2::is_override;
      using std::meta::reflection_v2::is_deleted;
      using std::meta::reflection_v2::is_defaulted;
      using std::meta::reflection_v2::is_explicit;
      using std::meta::reflection_v2::is_noexcept;
      using std::meta::reflection_v2::is_bit_field;
      using std::meta::reflection_v2::is_const;
      using std::meta::reflection_v2::is_volatile;
      using std::meta::reflection_v2::is_mutable_member;
      using std::meta::reflection_v2::is_lvalue_reference_qualified;
      using std::meta::reflection_v2::is_rvalue_reference_qualified;
      using std::meta::reflection_v2::has_static_storage_duration;
      using std::meta::reflection_v2::has_thread_storage_duration;
      using std::meta::reflection_v2::has_automatic_storage_duration;
      using std::meta::reflection_v2::has_internal_linkage;
      using std::meta::reflection_v2::has_module_linkage;
      using std::meta::reflection_v2::has_external_linkage;
      using std::meta::reflection_v2::has_linkage;
      using std::meta::reflection_v2::is_namespace_member;
      using std::meta::reflection_v2::is_function;
      using std::meta::reflection_v2::is_type;
      using std::meta::reflection_v2::is_type_alias;
      using std::meta::reflection_v2::is_namespace_alias;
#if __has_feature(entity_proxy_reflection)
      using std::meta::reflection_v2::is_entity_proxy;
#endif
      using std::meta::reflection_v2::is_template;
      using std::meta::reflection_v2::is_function_template;
      using std::meta::reflection_v2::is_variable_template;
      using std::meta::reflection_v2::is_class_template;
      using std::meta::reflection_v2::is_alias_template;
      using std::meta::reflection_v2::is_conversion_function_template;
      using std::meta::reflection_v2::is_operator_function_template;
      using std::meta::reflection_v2::is_literal_operator_template;
      using std::meta::reflection_v2::is_constructor_template;
      using std::meta::reflection_v2::is_concept;
      using std::meta::reflection_v2::is_structured_binding;
      using std::meta::reflection_v2::is_value;
      using std::meta::reflection_v2::is_object;
      using std::meta::reflection_v2::has_template_arguments;
      using std::meta::reflection_v2::has_default_member_initializer;
      using std::meta::reflection_v2::is_conversion_function;
      using std::meta::reflection_v2::is_operator_function;
      using std::meta::reflection_v2::is_literal_operator;
      using std::meta::reflection_v2::is_constructor;
      using std::meta::reflection_v2::is_default_constructor;
      using std::meta::reflection_v2::is_copy_constructor;
      using std::meta::reflection_v2::is_move_constructor;
      using std::meta::reflection_v2::is_assignment;
      using std::meta::reflection_v2::is_copy_assignment;
      using std::meta::reflection_v2::is_move_assignment;
      using std::meta::reflection_v2::is_destructor;
      using std::meta::reflection_v2::is_special_member_function;
      using std::meta::reflection_v2::is_user_provided;
      using std::meta::reflection_v2::is_user_declared;
      using std::meta::reflection_v2::is_structural_type;

      using std::meta::reflection_v2::reflect_constant;
      using std::meta::reflection_v2::reflect_object;
      using std::meta::reflection_v2::reflect_function;
      using std::meta::reflection_v2::member_offset;
      using std::meta::reflection_v2::offset_of;
      using std::meta::reflection_v2::size_of;
      using std::meta::reflection_v2::bit_size_of;

      using std::meta::reflection_v2::is_void_type;
      using std::meta::reflection_v2::is_null_pointer_type;
      using std::meta::reflection_v2::is_integral_type;
      using std::meta::reflection_v2::is_floating_point_type;
      using std::meta::reflection_v2::is_array_type;
      using std::meta::reflection_v2::is_pointer_type;
      using std::meta::reflection_v2::is_lvalue_reference_type;
      using std::meta::reflection_v2::is_rvalue_reference_type;
      using std::meta::reflection_v2::is_member_object_pointer_type;
      using std::meta::reflection_v2::is_member_function_pointer_type;
      using std::meta::reflection_v2::is_enum_type;
      using std::meta::reflection_v2::is_union_type;
      using std::meta::reflection_v2::is_function_type;
      using std::meta::reflection_v2::is_reflection_type;
      using std::meta::reflection_v2::is_reference_type;
      using std::meta::reflection_v2::is_arithmetic_type;
      using std::meta::reflection_v2::is_fundamental_type;
      using std::meta::reflection_v2::is_object_type;
      using std::meta::reflection_v2::is_scalar_type;
      using std::meta::reflection_v2::is_compound_type;
      using std::meta::reflection_v2::is_member_pointer_type;
      using std::meta::reflection_v2::is_const_type;
      using std::meta::reflection_v2::is_volatile_type;
      using std::meta::reflection_v2::is_trivial_type;
      using std::meta::reflection_v2::is_trivially_copyable_type;
      using std::meta::reflection_v2::is_standard_layout_type;
      using std::meta::reflection_v2::is_empty_type;
      using std::meta::reflection_v2::is_polymorphic_type;
      using std::meta::reflection_v2::is_abstract_type;
      using std::meta::reflection_v2::is_final_type;
      using std::meta::reflection_v2::is_aggregate_type;
      using std::meta::reflection_v2::is_consteval_only_type;
      using std::meta::reflection_v2::is_signed_type;
      using std::meta::reflection_v2::is_unsigned_type;
      using std::meta::reflection_v2::is_bounded_array_type;
      using std::meta::reflection_v2::is_unbounded_array_type;
      using std::meta::reflection_v2::is_scoped_enum_type;

      using std::meta::reflection_v2::is_constructible_type;
      using std::meta::reflection_v2::is_default_constructible_type;
      using std::meta::reflection_v2::is_copy_constructible_type;
      using std::meta::reflection_v2::is_move_constructible_type;
      using std::meta::reflection_v2::is_assignable_type;
      using std::meta::reflection_v2::is_copy_assignable_type;
      using std::meta::reflection_v2::is_move_assignable_type;
      using std::meta::reflection_v2::is_swappable_with_type;
      using std::meta::reflection_v2::is_swappable_type;
      using std::meta::reflection_v2::is_destructible_type;
      using std::meta::reflection_v2::is_trivially_constructible_type;
      using std::meta::reflection_v2::is_trivially_default_constructible_type;
      using std::meta::reflection_v2::is_trivially_copy_constructible_type;
      using std::meta::reflection_v2::is_trivially_move_constructible_type;
      using std::meta::reflection_v2::is_trivially_assignable_type;
      using std::meta::reflection_v2::is_trivially_copy_assignable_type;
      using std::meta::reflection_v2::is_trivially_move_assignable_type;
      using std::meta::reflection_v2::is_trivially_destructible_type;
      using std::meta::reflection_v2::is_nothrow_constructible_type;
      using std::meta::reflection_v2::is_nothrow_default_constructible_type;
      using std::meta::reflection_v2::is_nothrow_copy_constructible_type;
      using std::meta::reflection_v2::is_nothrow_move_constructible_type;
      using std::meta::reflection_v2::is_nothrow_assignable_type;
      using std::meta::reflection_v2::is_nothrow_copy_assignable_type;
      using std::meta::reflection_v2::is_nothrow_move_assignable_type;
      using std::meta::reflection_v2::is_nothrow_swappable_with_type;
      using std::meta::reflection_v2::is_nothrow_swappable_type;
      using std::meta::reflection_v2::is_nothrow_destructible_type;
#if __has_builtin(__builtin_is_implicit_lifetime)
      using std::meta::reflection_v2::is_implicit_lifetime_type;
#endif
      using std::meta::reflection_v2::has_virtual_destructor;
      using std::meta::reflection_v2::has_unique_object_representations;
      using std::meta::reflection_v2::rank;
      using std::meta::reflection_v2::extent;
      using std::meta::reflection_v2::is_same_type;
      using std::meta::reflection_v2::is_base_of_type;
      using std::meta::reflection_v2::is_convertible_type;
      using std::meta::reflection_v2::is_nothrow_convertible_type;
      using std::meta::reflection_v2::is_invocable_type;
      using std::meta::reflection_v2::is_invocable_r_type;
      using std::meta::reflection_v2::is_nothrow_invocable_type;
      using std::meta::reflection_v2::is_nothrow_invocable_r_type;

      using std::meta::reflection_v2::remove_const;
      using std::meta::reflection_v2::remove_volatile;
      using std::meta::reflection_v2::remove_cv;
      using std::meta::reflection_v2::add_const;
      using std::meta::reflection_v2::add_volatile;
      using std::meta::reflection_v2::add_cv;
      using std::meta::reflection_v2::remove_reference;
      using std::meta::reflection_v2::add_lvalue_reference;
      using std::meta::reflection_v2::add_rvalue_reference;
      using std::meta::reflection_v2::make_signed;
      using std::meta::reflection_v2::make_unsigned;
      using std::meta::reflection_v2::remove_extent;
      using std::meta::reflection_v2::remove_all_extents;
      using std::meta::reflection_v2::remove_pointer;
      using std::meta::reflection_v2::add_pointer;
      using std::meta::reflection_v2::remove_cvref;
      using std::meta::reflection_v2::decay;
      using std::meta::reflection_v2::common_type;
      using std::meta::reflection_v2::common_reference;
      using std::meta::reflection_v2::underlying_type;
      using std::meta::reflection_v2::invoke_result;
      using std::meta::reflection_v2::unwrap_reference;
      using std::meta::reflection_v2::unwrap_ref_decay;
      using std::meta::reflection_v2::tuple_size;
      using std::meta::reflection_v2::tuple_element;
      using std::meta::reflection_v2::variant_size;
      using std::meta::reflection_v2::variant_alternative;

#if __has_feature(parameter_reflection)
      using std::meta::reflection_v2::parameters_of;
      using std::meta::reflection_v2::has_ellipsis_parameter;
      using std::meta::reflection_v2::is_vararg_function;
      using std::meta::reflection_v2::has_default_argument;
      using std::meta::reflection_v2::is_explicit_object_parameter;
      using std::meta::reflection_v2::is_function_parameter;
      using std::meta::reflection_v2::return_type_of;
      using std::meta::reflection_v2::variable_of;
#endif

#if __has_feature(annotation_attributes)
      using std::meta::reflection_v2::annotations_of;
      using std::meta::reflection_v2::annotations_of_with_type;
      using std::meta::reflection_v2::annotation_of_type;
      using std::meta::reflection_v2::is_annotation;
      using std::meta::reflection_v2::annotate;
#endif

#if __has_feature(attribute_reflection)
      using std::meta::reflection_v2::is_attribute;
      using std::meta::reflection_v2::attribute_comparison;
      using std::meta::reflection_v2::operator|;
      using std::meta::reflection_v2::has_attribute;
      using std::meta::reflection_v2::is_unscoped_attribute;
      using std::meta::reflection_v2::is_clang_attribute;
      using std::meta::reflection_v2::is_gcc_attribute;
      using std::meta::reflection_v2::is_msvc_attribute;
      using std::meta::reflection_v2::attributes_of;
#endif

      using std::meta::reflection_v2::has_inaccessible_nonstatic_data_members;
      using std::meta::reflection_v2::has_inaccessible_bases;
      using std::meta::reflection_v2::is_access_specified;
      using std::meta::reflection_v2::reflect_invoke;
      using std::meta::reflection_v2::data_member_options;
      using std::meta::reflection_v2::alignment_of;
      using std::meta::reflection_v2::enumerator_options;
      using std::meta::reflection_v2::enumerator_spec;
      using std::meta::reflection_v2::is_enumerator_spec;
      using std::meta::reflection_v2::define_enum;
      using std::meta::reflection_v2::data_member_spec;
      using std::meta::reflection_v2::define_aggregate;

      using std::meta::reflection_v2::reflect_result;
      using std::meta::reflection_v2::reflect_value;
      using std::meta::reflection_v2::value_of;
      using std::meta::reflection_v2::test_types;
      using std::meta::reflection_v2::test_type;
      using std::meta::reflection_v2::test_trait;
      using std::meta::reflection_v2::define_class;
      using std::meta::reflection_v2::has_complete_definition;
      using std::meta::reflection_v2::reflect_constant_array;
      using std::meta::reflection_v2::reflect_constant_string;
    } // namespace reflection_v2
  } // namespace meta
} // namespace std
#endif // __has_feature(reflection)
